#include "common.h"
#include "Terrain.h"
#include "vk_wrap/VKW_ComputePipeline.h"

#include "DirectionalLight.h"

void Terrain::init(const VKW_Device& device, const VKW_CommandPool& graphics_pool, const VKW_CommandPool& transfer_pool, VKW_DescriptorPool& descriptor_pool, const VKW_Sampler* sampler, RenderPass<TerrainPushConstants, 3>& render_pass, const VKW_Path& height_path, const VKW_Path& albedo_path, const VKW_Path& normal_path, uint32_t mesh_res)
{
	material.init(device, descriptor_pool, render_pass, { Terrain::descriptor_set_layout }, { 2 }, "Terrain material");
	texture_sampler = sampler;

	// textures to be used
	// todo check if we need graphics pool for create_texture_from_path
	height_map = create_texture_from_path(
		&device,
		&graphics_pool,
		height_path,
		Texture_Type::Tex_R_Linear,
		"Terrain Height map"
	);

	curvatue.init(
		&device,
		height_map.get_width(),
		height_map.get_height(),
		Texture::find_format(device, Texture_Type::Tex_Float),
		VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		sharing_exlusive(),
		"Terrain Curvature"
	);

	// Compute curvature as a preprocessing step
	precompute_curvature(device, graphics_pool, descriptor_pool);

	// shading
	albedo = create_texture_from_path(
		&device,
		&graphics_pool,
		albedo_path,
		Texture_Type::Tex_RGB,
		"Terrain Albedo"
	);

	normal_map = create_texture_from_path(
		&device,
		&graphics_pool,
		normal_path,
		Texture_Type::Tex_RGB_Linear,
		"Terrain Normals"
	);

	// create cpu mesh
	std::vector<Vertex> terrain_vertices{};
	std::vector<uint32_t> terrain_indices{};

	for (uint32_t iy = 0; iy < mesh_res; iy++) {
		for (uint32_t ix = 0; ix < mesh_res; ix++) {
			float u = (static_cast<float>(ix)) / mesh_res;
			float v = (static_cast<float>(iy)) / mesh_res;
			float pos_x = (u - 0.5f) * 2;
			float pos_y = (v - 0.5f) * 2;

			// normal is ignored and just computed from the normal map
			terrain_vertices.push_back({ .position={pos_x,pos_y,0}, .uv_x=u, .normal={0,0,1}, .uv_y=v, .color={1,0,0,1} });
		}
	}

	for (uint32_t iy = 0; iy < mesh_res - 1; iy++) {
		for (uint32_t ix = 0; ix < mesh_res - 1; ix++) {
			terrain_indices.push_back(ix + (iy * mesh_res));
			terrain_indices.push_back(ix + 1 + (iy * mesh_res));
			terrain_indices.push_back(ix + 1 + ((iy + 1) * mesh_res));
			terrain_indices.push_back(ix + ((iy + 1) * mesh_res));
		}
	}
	
	Mesh::init(device, transfer_pool, terrain_vertices, terrain_indices);
}

void Terrain::set_descriptor_bindings()
{
	// set the bindings
	for (unsigned int i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
		const VKW_DescriptorSet& set = material.get_descriptor_set(i, 0);

		set.update(0, albedo.get_image_view(VK_IMAGE_ASPECT_COLOR_BIT), *texture_sampler);
		set.update(1, normal_map.get_image_view(VK_IMAGE_ASPECT_COLOR_BIT), *texture_sampler);
		set.update(2, height_map.get_image_view(VK_IMAGE_ASPECT_COLOR_BIT), *texture_sampler);
		set.update(3, curvatue.get_image_view(VK_IMAGE_ASPECT_COLOR_BIT), *texture_sampler);
	}
}

void Terrain::precompute_curvature(const VKW_Device& device, const VKW_CommandPool& graphics_pool, VKW_DescriptorPool& descriptor_pool)
{	
	VKW_DescriptorSetLayout curvature_descriptor_layout{};

	// curvature precompute descriptor set layout
	// read from height map
	curvature_descriptor_layout.add_binding(
		0,
		VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, // read only 
		VK_SHADER_STAGE_COMPUTE_BIT
	);

	// write into curvature texture
	curvature_descriptor_layout.add_binding(
		1,
		VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, // supports load, store and atomic operations
		VK_SHADER_STAGE_COMPUTE_BIT
	);
	curvature_descriptor_layout.init(&device, "Curvature Desc Layout");

	// descriptor sets
	VKW_DescriptorSet compute_desc_set{};
	compute_desc_set.init(&device, &descriptor_pool, curvature_descriptor_layout, "Curvature Desc Set");

	// transition layout of curvatue
	curvatue.transition_layout(&graphics_pool, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);

	// update descriptor sets
	compute_desc_set.update(0, height_map.get_image_view(VK_IMAGE_ASPECT_COLOR_BIT), *texture_sampler);
	compute_desc_set.update(1, curvatue.get_image_view(VK_IMAGE_ASPECT_COLOR_BIT), *texture_sampler, VK_IMAGE_LAYOUT_GENERAL);

	// compute pipeline
	VKW_ComputePipeline pipeline{};
	pipeline.add_descriptor_sets({ curvature_descriptor_layout });
	pipeline.init(&device, "shaders/terrain/curvature_comp.spv", "Curvature compute pipeline");

	VKW_CommandBuffer command_buffer{};
	command_buffer.init(
		&device,
		&graphics_pool,
		true,
		"Terrain Curvature CMD"
	);

	// execute
	command_buffer.begin_single_use();
	{
		pipeline.bind(command_buffer);
		compute_desc_set.bind(command_buffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline.get_layout());
		
		pipeline.dispatch(command_buffer, static_cast<uint32_t>(std::ceil(curvatue.get_width() / 16.0)), static_cast<uint32_t>(std::ceil(curvatue.get_height() / 16.0)), 1);
		
		Texture::transition_layout(command_buffer, curvatue, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
	}
	command_buffer.submit_single_use();

	curvature_descriptor_layout.del();
	pipeline.del();
	compute_desc_set.del();
}

RenderPass<TerrainPushConstants, 3> Terrain::create_render_pass(const VKW_Device* device, const std::array<VKW_DescriptorSetLayout, 3>& layouts, Texture& color_rt, Texture& depth_rt, VkSampleCountFlagBits sample_count, bool depth_only, bool wireframe_mode, bool bias_depth, int nr_shadow_cascades)
{
	RenderPass<TerrainPushConstants, 3> render_pass{};

	// Push constants
	VKW_PushConstant<TerrainPushConstants> push_constant{};
	push_constant.init(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT | VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0);

	// Graphics pipeline
	VKW_GraphicsPipeline graphics_pipeline{};

	VKW_Shader terrain_vert_shader{};
	terrain_vert_shader.init(device, "shaders/terrain/terrain_vert.spv", VK_SHADER_STAGE_VERTEX_BIT, "Terrain vertex shader");

	VKW_SpecializationConstants<int, 1> specialization_const{};
	specialization_const.init({ nr_shadow_cascades }, { 0 });

	VKW_Shader tess_ctrl_shader{};
	if (!depth_only) {
		tess_ctrl_shader.init(device, "shaders/terrain/terrain_tesc.spv", VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT, "Terrain tesselation control shader");
	}
	else {
		tess_ctrl_shader.init(device, "shaders/terrain/terrain_depth_tesc.spv", VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT, "Terrain-depth tesselation control shader", "main", specialization_const.get_info());
	}
	VKW_Shader tess_eval_shader{};
	if (!depth_only) {
		tess_eval_shader.init(device, "shaders/terrain/terrain_tese.spv", VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT, "Terrain tesselation evaluation shader");
	}
	else {
		tess_eval_shader.init(device, "shaders/terrain/terrain_depth_tese.spv", VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT, "Terrain-depth tesselation evaluation shader", "main", specialization_const.get_info());
	}

	VKW_Shader terrain_frag_shader{};
	terrain_frag_shader.init(device, "shaders/terrain/terrain_frag.spv", VK_SHADER_STAGE_FRAGMENT_BIT, "Terrain fragment shader", "main", specialization_const.get_info());

	graphics_pipeline.set_topology(VK_PRIMITIVE_TOPOLOGY_PATCH_LIST);
	if (wireframe_mode) {
		graphics_pipeline.set_wireframe_mode();
	}
	if (!depth_only) {
		graphics_pipeline.set_culling_mode();
	}
	graphics_pipeline.enable_depth_test();
	graphics_pipeline.enable_depth_write();

	graphics_pipeline.enable_tesselation();
	graphics_pipeline.set_tesselation_patch_size(4);

	if (!depth_only) {
		graphics_pipeline.add_shader_stages({ terrain_vert_shader, tess_ctrl_shader, tess_eval_shader, terrain_frag_shader });
	}
	else {
		graphics_pipeline.add_shader_stages({ terrain_vert_shader, tess_ctrl_shader, tess_eval_shader });
	}

	graphics_pipeline.add_descriptor_sets(layouts);

	graphics_pipeline.add_push_constants({ push_constant.get_range() });

	if (!depth_only) {
		graphics_pipeline.set_color_attachment_format(color_rt.get_format());
	}
	graphics_pipeline.set_depth_attachment_format(depth_rt.get_format());

	if (depth_only && bias_depth) {
		graphics_pipeline.enable_dynamic_depth_bias();
	}

	graphics_pipeline.set_sample_count(sample_count);

	graphics_pipeline.init(device, "Terrain graphics pipeline");

	terrain_vert_shader.del();
	tess_ctrl_shader.del();
	tess_eval_shader.del();
	terrain_frag_shader.del();

	render_pass.init(
		std::move(graphics_pipeline),
		layouts,
		push_constant
	);

	return render_pass;
}

VKW_DescriptorSetLayout Terrain::create_descriptor_set_layout(const VKW_Device& device)
{
	descriptor_set_layout = VKW_DescriptorSetLayout{};

	// terrain texture and sampler
	// albedo
	descriptor_set_layout.add_binding(
		0,
		VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
		VK_SHADER_STAGE_FRAGMENT_BIT
	);

	// normal map
	descriptor_set_layout.add_binding(
		1,
		VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
		VK_SHADER_STAGE_FRAGMENT_BIT
	);

	// height map
	descriptor_set_layout.add_binding(
		2,
		VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
		VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT | VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT | VK_SHADER_STAGE_FRAGMENT_BIT
	);

	// curvature map
	descriptor_set_layout.add_binding(
		3,
		VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
		VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT | VK_SHADER_STAGE_FRAGMENT_BIT
	);

	descriptor_set_layout.init(&device, "Terrain Desc Layout");

	return descriptor_set_layout;
}

void Terrain::del()
{
	height_map.del();
	curvatue.del();
	albedo.del();
	normal_map.del();
	Mesh::del();
	material.del();
}