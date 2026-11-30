#ifndef DEMO_CAMERA_H
#define DEMO_CAMERA_H

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>

namespace Poke
{
    class DemoCamera
    {
    public:
        struct KeyFrame
        {
            float time;
            glm::vec3 position;
            glm::vec3 target;
            float fov;
            bool cut = false;
        };

        DemoCamera(const DemoCamera &) = delete;
        DemoCamera &operator=(const DemoCamera &) = delete;

        static DemoCamera &Get()
        {
            static DemoCamera instance;
            return instance;
        }

        void Init(int w, int h);
        void Update(float dt);
        void Resize(int w, int h);

        void Restart() { m_time = 0.0f; }
        bool IsPlaying() const { return m_playing; }
        void SetPlaying(bool playing) { m_playing = playing; }

        const glm::mat4 &GetViewMatrix() const { return m_view; }
        const glm::mat4 &GetProjectionMatrix() const { return m_proj; }
        const glm::vec3 &GetPosition() const { return m_position; }
        const glm::vec3 &GetForward() const { return m_forward; }
        float GetFov() const { return m_fov; }

    private:
        DemoCamera() = default;
        ~DemoCamera() = default;

        void Transform();
        bool IsStill(size_t from, size_t to) const;

    private:
        std::vector<KeyFrame> m_keyframes;
        float m_time = 0.0f;
        bool m_playing = false;
        bool m_loop = true;

        glm::vec3 m_position{0.0f};
        glm::vec3 m_forward{0.0f, 0.0f, -1.0f};
        glm::vec3 m_up{0.0f, 1.0f, 0.0f};
        float m_fov;

        glm::mat4 m_view{1.0f};
        glm::mat4 m_proj{1.0f};

        int m_width = 1200;
        int m_height = 800;
        float m_nearPlane = 0.1f;
        float m_farPlane = 1000.0f;
    };
}

#endif