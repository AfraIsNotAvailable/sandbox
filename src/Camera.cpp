#include "Camera.hpp"

namespace gps {

    // Camera constructor
    Camera::Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp) {
        this->cameraPosition = cameraPosition;
        this->cameraTarget = cameraTarget;
        
        // We assume the world 'Up' is strictly Y-axis for the initial calculation
        this->cameraUpDirection = cameraUp;

        // 1. Calculate the initial Front vector (Target - Position)
        // This sets the direction we are initially looking
        this->cameraFrontDirection = glm::normalize(cameraTarget - cameraPosition);

        // 2. Calculate the Right vector
        // Cross product of Front and World Up gives a vector perpendicular to both (pointing Right)
        this->cameraRightDirection = glm::normalize(glm::cross(this->cameraFrontDirection, glm::vec3(0.0f, 1.0f, 0.0f)));
        
        // 3. Recalculate the local Up vector 
        // (Start fresh to ensure our camera axis are perfectly 90 degrees)
        this->cameraUpDirection = glm::normalize(glm::cross(this->cameraRightDirection, this->cameraFrontDirection));
    }

    glm::mat4 Camera::getViewMatrix() {
        return glm::lookAt(cameraPosition, cameraPosition + cameraFrontDirection, cameraUpDirection);
    }

    void Camera::move(MOVE_DIRECTION direction, float speed) {
        switch (direction) {
            case MOVE_FORWARD:
                cameraPosition += cameraFrontDirection * speed;
                break;
            case MOVE_BACKWARD:
                cameraPosition -= cameraFrontDirection * speed;
                break;
            case MOVE_RIGHT:
                cameraPosition += cameraRightDirection * speed;
                break;
            case MOVE_LEFT:
                cameraPosition -= cameraRightDirection * speed;
                break;
            case MOVE_UP:
                cameraPosition += glm::vec3(0.0f, 1.0f, 0.0f) * speed;
                break;
            case MOVE_DOWN:
                cameraPosition -= glm::vec3(0.0f, 1.0f, 0.0f) * speed;
                break;
        }
    }

    void Camera::rotate(float pitch, float yaw) {
        glm::vec3 front;
        
        // Convert Euler Angles (Pitch/Yaw) to a 3D directional vector
        front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
        front.y = sin(glm::radians(pitch));
        front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));

        this->cameraFrontDirection = glm::normalize(front);

        // Recalculate Right and Up vectors
        // We normalize the cross product to get a vector of length 1 pointing right
        this->cameraRightDirection = glm::normalize(glm::cross(this->cameraFrontDirection, glm::vec3(0.0f, 1.0f, 0.0f)));
        this->cameraUpDirection = glm::normalize(glm::cross(this->cameraRightDirection, this->cameraFrontDirection));
    }
    
    // --- Public Getters for Main.cpp ---
    glm::vec3 Camera::getPosition() {
        return cameraPosition;
    }

    glm::vec3 Camera::getFrontDirection() {
        return cameraFrontDirection;
    }
}