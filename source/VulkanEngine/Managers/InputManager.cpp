
#include "InputManager.hpp"
#include <GLFW/glfw3.h>

namespace NVulkanEngine
{
	void CInputManager::ProcessKeyboardInputs(GLFWwindow* window, int key, int scancode, int action, int mods)
	{
		if (key >= 0 && key < s_NumKeys)
		{
			if (action == GLFW_PRESS)
			{
				m_Keys[key]       = true;
				m_KeyPresses[key] = true;
			}
			else if (action == GLFW_RELEASE)
			{
				m_Keys[key] = false;
			}
		}

		if (action == GLFW_PRESS)
		{
			switch (key)
			{
			case GLFW_KEY_ESCAPE:
				m_KeyStatus.m_Esc = true;
				break;
			case GLFW_KEY_LEFT_SHIFT:
				m_KeyStatus.m_Shift = true;
				break;
			case GLFW_KEY_W:
				m_KeyStatus.m_Forward = true;
				break;
			case GLFW_KEY_A:
				m_KeyStatus.m_Left = true;
				break;
			case GLFW_KEY_S:
				m_KeyStatus.m_Backward = true;
				break;
			case GLFW_KEY_D:
				m_KeyStatus.m_Right = true;
				break;
			case GLFW_KEY_E:
				m_KeyStatus.m_Up = true;
				break;
			case GLFW_KEY_Q:
				m_KeyStatus.m_Down = true;
				break;
			}
		}
		else if (action == GLFW_RELEASE)
		{
			switch (key)
			{
			case GLFW_KEY_ESCAPE:
				m_KeyStatus.m_Esc = false;
				break;
			case GLFW_KEY_LEFT_SHIFT:
				m_KeyStatus.m_Shift = false;
				break;
			case GLFW_KEY_W:
				m_KeyStatus.m_Forward = false;
				break;
			case GLFW_KEY_A:
				m_KeyStatus.m_Left = false;
				break;
			case GLFW_KEY_S:
				m_KeyStatus.m_Backward = false;
				break;
			case GLFW_KEY_D:
				m_KeyStatus.m_Right = false;
				break;
			case GLFW_KEY_E:
				m_KeyStatus.m_Up = false;
				break;
			case GLFW_KEY_Q:
				m_KeyStatus.m_Down = false;
				break;
			}
		}
	}

	void CInputManager::ProcessMouseInput(GLFWwindow* window, int button, int action, int mods)
	{
		if (action == GLFW_PRESS)
		{
			switch (button)
			{
			case GLFW_MOUSE_BUTTON_RIGHT:
				m_MouseStatus.m_RightButton = true;
				m_MouseStatus.m_FirstTimePressed = true;
				break;
			}
		}
		else if (action == GLFW_RELEASE)
		{
			switch (button)
			{
			case GLFW_MOUSE_BUTTON_RIGHT:
				m_MouseStatus.m_RightButton = false;
				break;
			}
		}
	}

	bool CInputManager::IsKeyDown(int glfwKey) const
	{
		return glfwKey >= 0 && glfwKey < s_NumKeys && m_Keys[glfwKey];
	}

	bool CInputManager::WasKeyPressed(int glfwKey) const
	{
		return glfwKey >= 0 && glfwKey < s_NumKeys && m_KeyPresses[glfwKey];
	}

	void CInputManager::ClearKeyPresses()
	{
		for (bool& pressed : m_KeyPresses)
			pressed = false;
	}

	void CInputManager::SetExternalCamera(bool enabled)
	{
		m_UseExternalCamera = enabled;
	}

	void CInputManager::SetExternalCameraPose(const glm::vec3& position, const glm::vec3& direction, const glm::vec3& up, float fovDegrees)
	{
		m_ExternalPosition  = position;
		m_ExternalDirection = glm::normalize(direction);
		m_ExternalUp        = up;
		m_ExternalFov       = fovDegrees;
	}

	void CInputManager::UpdateCameraTransforms(SInternalContext* context, float deltaTime)
	{
		if (m_UseExternalCamera)
		{
			m_Camera.SetPosition(m_ExternalPosition);
			m_Camera.SetDirection(m_ExternalDirection);
			m_Camera.SetUp(m_ExternalUp);
			m_Camera.SetFovDegrees(m_ExternalFov);
			m_Camera.SetNear(10.0f);
			m_Camera.SetFar(250000.0f);
			m_Camera.UpdateCamera(context->m_RenderResolution);
			return;
		}

		m_Camera.SetFovDegrees(90.0f); // Back to the free fly camera's field of view
		const float sensitivity_mouse = 1.0f;
		const float sensitivity_keys  = m_KeyStatus.m_Shift ? 8.0f : 2.0f;

		glm::vec3 cameraPosition  = m_Camera.GetPosition();
		glm::vec3 cameraDirection = m_Camera.GetDirection();
		glm::vec3 cameraUp        = m_Camera.GetUp();


		if (m_MouseStatus.m_RightButton)
		{
			if (m_MouseStatus.m_FirstTimePressed)
			{
				glfwGetCursorPos(context->m_GLFWWindow, &m_MouseStatus.m_MouseX, &m_MouseStatus.m_MouseY);
				m_MouseStatus.m_FirstTimePressed = false;
			}

			double previousMouseX = m_MouseStatus.m_MouseX;
			double previousMouseY = m_MouseStatus.m_MouseY;

			double currentMouseX, currentMouseY;
			glfwGetCursorPos(context->m_GLFWWindow, &currentMouseX, &currentMouseY);

			float offsetX = static_cast<float>(previousMouseX - currentMouseX);
			float offsetY = static_cast<float>(currentMouseY  - previousMouseY);

			offsetX *= (deltaTime + sensitivity_mouse);
			offsetY *= (deltaTime + sensitivity_mouse);

			m_CameraTransforms.m_Yaw   += offsetX;
			m_CameraTransforms.m_Pitch += offsetY;

			if (m_CameraTransforms.m_Pitch > 89.0f)
				m_CameraTransforms.m_Pitch = 89.0f;

			if (m_CameraTransforms.m_Pitch < -89.0f)
				m_CameraTransforms.m_Pitch = -89.0f;

			m_MouseStatus.m_MouseX = currentMouseX;
			m_MouseStatus.m_MouseY = currentMouseY;
		}

		constexpr float pi = glm::pi<glm::float32>();
		float yawRadians   = m_CameraTransforms.m_Yaw * (pi / 180.0f);
		float pitchRadians = m_CameraTransforms.m_Pitch * (pi / 180.0f);

		glm::vec3 lookDirection;
		lookDirection.x = -sin(yawRadians) * cos(pitchRadians);
		lookDirection.y = -sin(pitchRadians);
		lookDirection.z = -cos(yawRadians) * cos(pitchRadians);

		glm::vec3 cameraFront = glm::normalize(lookDirection);

		static float cameraAcceleration = 0.0f;

		if (m_KeyStatus.m_Forward)
		{
			cameraPosition += cameraFront * (deltaTime + sensitivity_keys);
		}
		if (m_KeyStatus.m_Backward)
		{
			cameraPosition -= cameraFront * (deltaTime + sensitivity_keys);
		}
		if (m_KeyStatus.m_Left)
		{
			cameraPosition -= glm::normalize(glm::cross(cameraDirection, cameraUp)) * (deltaTime + sensitivity_keys);
		}
		if (m_KeyStatus.m_Right)
		{
			cameraPosition += glm::normalize(glm::cross(cameraDirection, cameraUp)) * (deltaTime + sensitivity_keys);
		}
		if (m_KeyStatus.m_Up)
		{
			cameraPosition.y += (deltaTime + sensitivity_keys);
		}
		if (m_KeyStatus.m_Down)
		{
			cameraPosition.y -= (deltaTime + sensitivity_keys);
		}

		m_Camera.SetPosition(cameraPosition);
		m_Camera.SetDirection(cameraFront);
		m_Camera.SetNear(10.0f);
		m_Camera.SetFar(250000.0f);
		m_Camera.UpdateCamera(context->m_RenderResolution);
	}

	CCamera* CInputManager::GetCamera()
	{
		return &m_Camera;
	}
}
