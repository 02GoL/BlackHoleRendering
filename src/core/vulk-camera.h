#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class Camera {
    public:
        void orbit(float mouseDeltaX, float mouseDeltaY) {
            yaw += mouseDeltaX * orbitSpeed;
            pitch -= mouseDeltaY * orbitSpeed; 
            
            // Constrain pitch to avoid flipping over the poles
            pitch = glm::clamp(pitch, -89.0f, 89.0f);
        }

        void zoom(float scrollDelta) {
            distance -= scrollDelta * zoomSpeed;
            distance = glm::max(distance, 0.1f); // Prevent negative distance
        }

        void pan(float mouseDeltaX, float mouseDeltaY) {
            glm::vec3 position = getPosition();
            
            glm::vec3 forward = glm::normalize(target - position);
            glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
            glm::vec3 up = glm::normalize(glm::cross(right, forward));

            target -= right * mouseDeltaX * panSpeed;
            target += up * mouseDeltaY * panSpeed;
        }

        glm::vec3 getPosition() {
            glm::vec3 position;
            position.x = target.x + distance * cos(glm::radians(pitch)) * sin(glm::radians(yaw));
            position.y = target.y + distance * sin(glm::radians(pitch));
            position.z = target.z + distance * cos(glm::radians(pitch)) * cos(glm::radians(yaw));
            return position;
        }

        glm::mat4 getViewMatrix() {
            return glm::lookAt(getPosition(), target, glm::vec3(0.0f, 1.0f, 0.0f));
        }

    private:
        glm::vec3 target = glm::vec3(0.0f, 0.0f, 0.0f); // What the camera is looking at
        float distance = 5.0f;                          // Distance from the target
        float yaw = 0.0f;                               // Horizontal angle in degrees
        float pitch = 30.0f;                             // Vertical angle in degrees

        float orbitSpeed = 0.5f;
        float panSpeed = 0.01f;
        float zoomSpeed = 0.5f;
        
};