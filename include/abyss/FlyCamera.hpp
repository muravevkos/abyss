#pragma once
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace abyss {
class FlyCamera {
    std::array<float,3> position_{0.f, 3.5f, -20.f};
    float yaw_=0.f, pitch_=-0.075f;
    double lastX_=0, lastY_=0;
    bool captured_=false, firstMouse_=true;
    static constexpr float pi=3.14159265358979323846f;
public:
    const std::array<float,3>& position() const { return position_; }
    float yaw() const { return yaw_; }
    float pitch() const { return pitch_; }
    bool captured() const { return captured_; }
    void update(GLFWwindow* window, float dt) {
        if(glfwGetKey(window, GLFW_KEY_ESCAPE)==GLFW_PRESS && captured_) {
            captured_=false; firstMouse_=true;
            glfwSetInputMode(window,GLFW_CURSOR,GLFW_CURSOR_NORMAL);
        }
        if(glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_RIGHT)==GLFW_PRESS && !captured_) {
            captured_=true; firstMouse_=true;
            glfwSetInputMode(window,GLFW_CURSOR,GLFW_CURSOR_DISABLED);
        }
        if(captured_) {
            double x,y; glfwGetCursorPos(window,&x,&y);
            if(firstMouse_) { lastX_=x; lastY_=y; firstMouse_=false; }
            const float sensitivity=0.0025f;
            yaw_+=float(x-lastX_)*sensitivity;
            pitch_=std::clamp(pitch_-float(y-lastY_)*sensitivity,-1.52f,1.52f);
            lastX_=x;lastY_=y;
        }
        const float cy=std::cos(yaw_),sy=std::sin(yaw_);
        const std::array<float,3> forward{sy,0.f,cy},right{cy,0.f,-sy};
        float speed=10.f;
        if(glfwGetKey(window,GLFW_KEY_LEFT_SHIFT)==GLFW_PRESS) speed*=5.f;
        if(glfwGetKey(window,GLFW_KEY_LEFT_CONTROL)==GLFW_PRESS) speed*=0.25f;
        const float step=speed*std::clamp(dt,0.f,0.1f);
        auto move=[&](const std::array<float,3>& dir,float amount) {
            for(int i=0;i<3;++i) position_[i]+=dir[i]*amount;
        };
        if(glfwGetKey(window,GLFW_KEY_W)==GLFW_PRESS) move(forward,step);
        if(glfwGetKey(window,GLFW_KEY_S)==GLFW_PRESS) move(forward,-step);
        if(glfwGetKey(window,GLFW_KEY_D)==GLFW_PRESS) move(right,step);
        if(glfwGetKey(window,GLFW_KEY_A)==GLFW_PRESS) move(right,-step);
        if(glfwGetKey(window,GLFW_KEY_SPACE)==GLFW_PRESS) position_[1]+=step;
        if(glfwGetKey(window,GLFW_KEY_Q)==GLFW_PRESS) position_[1]-=step;
        if(glfwGetKey(window,GLFW_KEY_R)==GLFW_PRESS) {
            position_={0.f,3.5f,-20.f};yaw_=0.f;pitch_=-0.075f;
        }
    }
};
}
