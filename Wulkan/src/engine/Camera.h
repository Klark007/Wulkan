#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Exception.h"

#define _USE_MATH_DEFINES
#include <cmath>

// Camera class which can generate view and projection matrices

class Camera
{
public:
	Camera() = default;
	Camera(glm::vec3 pos, glm::vec3 des, unsigned int res_x, unsigned int res_y, float focx, float focy, float near_plane, float far_plane);
	Camera(glm::vec3 pos, glm::vec3 des, unsigned int res_x, unsigned int res_y, float fov, float near_plane, float far_plane);

	void set_pos(glm::vec3 pos) { position = pos; }
	void look_at(glm::vec3 des) { set_dir(des - position); }

	inline void set_dir(glm::vec3 dir);

	inline void set_aspect_ratio(unsigned int r_x, unsigned int r_y);
	inline void set_virtual_camera_enabled(bool enabled);
	void add_yaw(float d_yaw) { set_yaw(m_yaw + d_yaw); };
	void add_pitch(float d_pitch) { set_pitch(m_pitch + d_pitch); };
	void set_yaw(float yaw) { this->m_yaw = yaw; };
	inline void set_pitch(float pitch);
	void set_near_plane(float m_near) { m_z_near = m_near; };
	void set_far_plane(float m_far) { m_z_far = m_far; };
	void set_orthographic_projection_height(float h) { ortho_height = h; };
private:
	glm::vec3 position;

	float m_yaw = 0;
	float m_pitch = 0;

	unsigned int res_x;
	unsigned int res_y;
	float foc_x = -1; // set to invalid values if camera is constructed using fov and not focal length x and y
	float foc_y = -1;
	float fov = 0;
	float ortho_height;
	float m_z_near;
	float m_z_far;

	bool freeze_virtual_camera = false;
	glm::mat4 virtual_view_mat;
	glm::vec3 virtual_pos;
	glm::vec3 virtual_dir;

public:
	[[nodiscard]] inline glm::mat4 generate_view_mat() const;
	[[nodiscard]] inline glm::mat4 generate_view_mat_LHS() const;
	[[nodiscard]] inline glm::mat4 generate_virtual_view_mat() const;
	[[nodiscard]] inline glm::mat4 generate_projection_mat() const;
	// ortho_height (scale how big projection plane is) is default initialized to zero
	[[nodiscard]] inline glm::mat4 generate_ortho_mat() const;
	[[nodiscard]] glm::vec3 get_pos() const { return position; };
	[[nodiscard]] inline glm::vec3 get_virtual_pos() const;
	[[nodiscard]] inline glm::vec3 get_virtual_dir() const;
	[[nodiscard]] glm::vec3 get_des() const { return position + get_dir(); };
	[[nodiscard]] inline glm::vec3 get_dir() const;
	[[nodiscard]] inline glm::vec3 get_up() const;
	[[nodiscard]] inline float get_focal_len_x() const;
	[[nodiscard]] inline float get_focal_len_y() const;

	[[nodiscard]] float get_yaw() const { return m_yaw; };
	[[nodiscard]] float get_pitch() const { return m_pitch; };
	[[nodiscard]] float get_aspect_ratio() const { return static_cast<float>(res_x) / static_cast<float>(res_y); };
	[[nodiscard]] unsigned int get_resolution_x() const { return res_x; };
	[[nodiscard]] unsigned int get_resolution_y() const { return res_y; };

	[[nodiscard]] float get_near_plane() const { return m_z_near; };
	[[nodiscard]] float get_far_plane() const { return m_z_far; };

	[[nodiscard]] bool points_up() const { return get_up().z > 0; };
	[[nodiscard]] inline float linearize_depth(float d) const;
};

void Camera::set_dir(glm::vec3 dir)
{
	dir = glm::normalize(dir);

	m_yaw = atan2(dir.y, dir.x);
	m_pitch = asin(dir.z);
}

inline void Camera::set_aspect_ratio(unsigned int r_x, unsigned int r_y)
{
	res_x = r_x;
	res_y = r_y;
}

inline void Camera::set_virtual_camera_enabled(bool enabled)
{
	freeze_virtual_camera = enabled;
	if (freeze_virtual_camera) {
		virtual_view_mat = generate_view_mat();
		virtual_pos = get_pos();
		virtual_dir = get_dir();
	}
}

inline void Camera::set_pitch(float pitch)
{
	// limit pitch
	this->m_pitch = std::fmaxf(pitch, (float)(-M_PI_2 + 1e-5));
	this->m_pitch = std::fminf(this->m_pitch, (float)(M_PI_2 - 1e-5));
}

inline glm::mat4 Camera::generate_view_mat() const
{
	return glm::lookAt(position, position + get_dir(), get_up());
}

inline glm::mat4 Camera::generate_view_mat_LHS() const
{
	// LHS lookAt for exporting
	return glm::lookAtLH(position, position + get_dir(), get_up());
}

inline glm::mat4 Camera::generate_virtual_view_mat() const
{
	if (freeze_virtual_camera) {
		return virtual_view_mat;
	}
	return generate_view_mat();
}

inline glm::mat4 Camera::generate_projection_mat() const {
	return glm::perspective(fov, get_aspect_ratio(), m_z_near, m_z_far);
}

inline glm::mat4 Camera::generate_ortho_mat() const
{
	float aspect = get_aspect_ratio();
	return glm::ortho(-ortho_height * aspect, ortho_height * aspect, -ortho_height, ortho_height, m_z_near, m_z_far);
}

inline glm::vec3 Camera::get_virtual_pos() const
{
	if (freeze_virtual_camera) {
		return virtual_pos;
	}
	else {
		return get_pos();
	}
}

inline glm::vec3 Camera::get_virtual_dir() const
{
	if (freeze_virtual_camera) {
		return virtual_dir;
	}
	else {
		return get_dir();
	}
}

// calculate dir given yaw and pitch
inline glm::vec3 Camera::get_dir() const
{
	glm::vec3 dir;

	dir.x = (float)(cos(m_yaw) * cos(m_pitch));
	dir.y = (float)(sin(m_yaw) * cos(m_pitch));
	dir.z = (float)sin(m_pitch);

	return dir;
}

// calculate up given yaw and pitch (dir pitched up by PI/2)
inline glm::vec3 Camera::get_up() const
{
	glm::vec3 up;

	float up_pitch = m_pitch + (float)M_PI_2;

	up.x = (float)(cos(m_yaw) * cos(up_pitch));
	up.y = (float)(sin(m_yaw) * cos(up_pitch));
	up.z = (float)sin(up_pitch);

	return up;
}

inline float Camera::get_focal_len_x() const
{
	if (foc_x == -1) {
		throw RuntimeException("Tried to access focal length x of camera that was initalized with field of view", __FILE__, __LINE__);
	}
	return foc_x;
}

inline float Camera::get_focal_len_y() const
{
	if (foc_y == -1) {
		throw RuntimeException("Tried to access focal length y of camera that was initalized with field of view", __FILE__, __LINE__);
	}
	return foc_y;
}

// compute linear depth
inline float Camera::linearize_depth(float d) const
{
	return m_z_near * m_z_far / (m_z_far + d * (m_z_near - m_z_far));
}