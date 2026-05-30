#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

// A first-person fly camera driven by WASD (+QE for up/down) and mouse look.
class Camera {
public:
    enum class Move { Forward, Backward, Left, Right, Up, Down };

    explicit Camera(glm::vec3 position = glm::vec3(0.0f, 0.0f, 5.0f))
        : position_(position) {
        updateVectors();
    }

    glm::mat4 viewMatrix() const {
        return glm::lookAt(position_, position_ + front_, up_);
    }

    glm::vec3 position() const { return position_; }

    void processKeyboard(Move dir, float dt) {
        float v = speed_ * dt;
        switch (dir) {
            case Move::Forward:  position_ += front_ * v; break;
            case Move::Backward: position_ -= front_ * v; break;
            case Move::Left:     position_ -= right_ * v; break;
            case Move::Right:    position_ += right_ * v; break;
            case Move::Up:       position_ += worldUp_ * v; break;
            case Move::Down:     position_ -= worldUp_ * v; break;
        }
    }

    // dx/dy are raw mouse deltas in pixels.
    void processMouse(float dx, float dy) {
        yaw_ += dx * sensitivity_;
        pitch_ += dy * sensitivity_;
        if (pitch_ > 89.0f) pitch_ = 89.0f;
        if (pitch_ < -89.0f) pitch_ = -89.0f;
        updateVectors();
    }

private:
    void updateVectors() {
        glm::vec3 f;
        f.x = cos(glm::radians(yaw_)) * cos(glm::radians(pitch_));
        f.y = sin(glm::radians(pitch_));
        f.z = sin(glm::radians(yaw_)) * cos(glm::radians(pitch_));
        front_ = glm::normalize(f);
        right_ = glm::normalize(glm::cross(front_, worldUp_));
        up_ = glm::normalize(glm::cross(right_, front_));
    }

    glm::vec3 position_;
    glm::vec3 front_{0.0f, 0.0f, -1.0f};
    glm::vec3 up_{0.0f, 1.0f, 0.0f};
    glm::vec3 right_{1.0f, 0.0f, 0.0f};
    glm::vec3 worldUp_{0.0f, 1.0f, 0.0f};

    float yaw_ = -90.0f;   // facing -Z
    float pitch_ = 0.0f;
    float speed_ = 3.0f;
    float sensitivity_ = 0.1f;
};
