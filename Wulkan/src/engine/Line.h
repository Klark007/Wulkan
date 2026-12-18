#pragma once

#include "Mesh.h"
#include "Renderpass.h"

class Line : public Shape
{
public:
	Line() = default;
	void init(const VKW_Device& device, const VKW_CommandPool& transfer_pool, VKW_DescriptorPool& descriptor_pool, RenderPass<PushConstants, 1>& render_pass, const std::vector<glm::vec3>& points, const std::vector<uint32_t>& indices, const glm::vec4& color);
	void init(const VKW_Device& device, const VKW_CommandPool& transfer_pool, VKW_DescriptorPool& descriptor_pool, RenderPass<PushConstants, 1>& render_pass, const std::vector<glm::vec3>& points, const std::vector<uint32_t>& indices, const std::vector<glm::vec4>& colors);
	
	// creates singleton render pass, needs to be deleted by caller of function
	static RenderPass<PushConstants, 1> create_render_pass(const VKW_Device* device, const std::array<VKW_DescriptorSetLayout, 1>& layouts, Texture& color_rt, Texture& depth_rt, VkSampleCountFlagBits sample_count);

	void del() override;

	inline void draw(const VKW_CommandBuffer& command_buffer, uint32_t current_frame) override;
protected:
	std::vector<Vertex> vertices;
	VKW_Buffer vertex_buffer;
	VkDeviceAddress vertex_address = 0;

	MaterialInstance<PushConstants, 0> material;

	VKW_Buffer index_buffer;
	uint32_t nr_indices = 0;
public:
	// update vertex position. Needs to be the same length as original vertices
	void update_vertices(const std::vector<glm::vec3>& points);

	void set_lod_level(int lod_level) override { m_lod_level = lod_level; };
	void set_model_matrix(const glm::mat4& m) override { m_model = m; };
	void set_cascade_idx(int idx) override { m_cascade_idx = idx; };
	inline void set_visualization_mode(VisualizationMode mode) override;
	void set_instance_count(uint32_t count) override { m_instance_count = count; };
	inline  void set_instance_buffer_address(const std::array<VkDeviceAddress, MAX_FRAMES_IN_FLIGHT>& addresses) override;
	glm::vec3 get_instance_position(uint32_t instance = 0) override;
};

inline void Line::draw(const VKW_CommandBuffer& command_buffer, uint32_t current_frame)
{
	material.bind(
		command_buffer,
		current_frame,
		{
			.model = m_model,
			.inv_model = m_inv_model,
			.vertex_buffer = vertex_address,
			.instance_buffer = m_instance_buffer_addresses[current_frame],
			.cascade_idx = m_cascade_idx,
			.lod_level = m_lod_level,
		}
	);

	// bind index buffer and draw
	vkCmdBindIndexBuffer(command_buffer, index_buffer, 0, VK_INDEX_TYPE_UINT32);
	vkCmdDrawIndexed(command_buffer, nr_indices, m_instance_count, 0, 0, 0);
}

inline void Line::set_visualization_mode([[maybe_unused]] VisualizationMode mode)
{
	throw NotImplementedException("set_visualization_mode not implemented for Line class", __FILE__, __LINE__);
}

inline void Line::set_instance_buffer_address([[maybe_unused]] const std::array<VkDeviceAddress, MAX_FRAMES_IN_FLIGHT>& addresses)
{
	throw NotImplementedException("set_instance_buffer_address not implemented for Line class", __FILE__, __LINE__);
}

inline glm::vec3 Line::get_instance_position(uint32_t instance)
{
	assert(instance < m_instance_count && "Attempt to get position with invalid instance");
	return { m_model[3] };
}
