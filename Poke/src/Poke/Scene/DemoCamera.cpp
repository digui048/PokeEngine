#include "DemoCamera.h"

#include <algorithm>
#include <cmath>

using namespace Poke;

namespace
{
    glm::vec3 CatmullRom(const glm::vec3 &p0, const glm::vec3 &p1, const glm::vec3 &p2, const glm::vec3 &p3, float t)
    {
        float t2 = t * t;
        float t3 = t2 * t;
        return 0.5f * ((2.0f * p1) + (-p0 + p2) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
    }
}

void DemoCamera::Init(int w, int h)
{
    Resize(w, h);
    m_time = 0.0f;

    m_keyframes = {
        {0.00f, {-1.05f, 6.31f, 34.00f}, {0.80f, 0.60f, 34.00f}, 40.0f},
        {1.00f, {0.12f, 6.17f, 34.00f}, {2.06f, 0.65f, 34.00f}, 40.0f},
        {2.00f, {1.17f, 5.71f, 34.00f}, {3.32f, 0.66f, 34.00f}, 40.0f},
        {3.00f, {2.23f, 5.07f, 34.00f}, {4.58f, 0.66f, 34.00f}, 40.0f},
        {3.50f, {2.70f, 4.46f, 33.99f}, {5.20f, 0.65f, 34.00f}, 40.8f},
        {4.00f, {3.11f, 3.91f, 33.98f}, {5.71f, 1.02f, 34.00f}, 42.7f},
        {4.50f, {3.67f, 3.43f, 33.98f}, {6.15f, 1.47f, 34.01f}, 45.1f},
        {5.00f, {4.33f, 3.23f, 34.01f}, {6.58f, 1.93f, 34.02f}, 47.1f},
        {5.50f, {4.88f, 3.38f, 34.07f}, {7.04f, 2.36f, 34.01f}, 48.1f},
        {6.00f, {5.43f, 3.56f, 34.14f}, {7.58f, 2.67f, 33.99f}, 48.7f},
        {6.50f, {6.08f, 3.47f, 34.24f}, {8.20f, 2.70f, 33.94f}, 49.1f},
        {7.00f, {6.75f, 3.36f, 34.37f}, {8.82f, 2.67f, 33.84f}, 49.5f},
        {7.50f, {7.31f, 3.40f, 34.05f}, {9.39f, 2.79f, 33.61f}, 49.8f},
        {8.00f, {7.88f, 3.47f, 33.45f}, {10.01f, 2.90f, 33.55f}, 50.0f},
        {8.50f, {8.60f, 3.59f, 32.99f}, {10.62f, 3.01f, 33.67f}, 50.0f},
        {9.00f, {9.38f, 3.82f, 32.72f}, {11.17f, 3.12f, 33.94f}, 50.0f},
        {9.50f, {10.19f, 4.14f, 32.64f}, {11.63f, 3.23f, 34.36f}, 50.0f},
        {10.00f, {11.01f, 4.51f, 32.78f}, {11.95f, 3.34f, 34.88f}, 50.0f},
        {10.50f, {11.78f, 4.89f, 33.14f}, {12.13f, 3.45f, 35.47f}, 50.0f},
        {11.00f, {12.45f, 5.24f, 33.66f}, {12.13f, 3.56f, 36.09f}, 49.7f},
        {11.50f, {12.99f, 5.66f, 34.30f}, {11.97f, 3.67f, 36.69f}, 48.5f},
        {12.00f, {13.39f, 6.11f, 35.07f}, {11.65f, 3.78f, 37.22f}, 46.8f},
        {12.50f, {13.57f, 6.58f, 35.97f}, {11.20f, 3.89f, 37.64f}, 44.9f},
        {13.00f, {13.47f, 7.02f, 36.93f}, {10.65f, 4.00f, 37.92f}, 43.3f},
        {13.50f, {13.05f, 7.41f, 37.85f}, {10.04f, 4.11f, 38.05f}, 42.1f},
        {14.00f, {12.34f, 7.71f, 38.63f}, {9.43f, 4.22f, 38.00f}, 41.6f},
        {14.50f, {11.43f, 7.98f, 39.16f}, {8.85f, 4.33f, 37.79f}, 41.1f},
        {15.00f, {10.42f, 8.23f, 39.41f}, {8.35f, 4.44f, 37.43f}, 40.6f},
        {15.50f, {9.38f, 8.47f, 39.35f}, {7.96f, 4.55f, 36.94f}, 40.3f},
        {16.00f, {8.42f, 8.72f, 39.01f}, {7.72f, 4.66f, 36.37f}, 40.1f},
        {16.50f, {7.60f, 9.01f, 38.41f}, {7.65f, 4.77f, 35.76f}, 40.0f},
        {17.00f, {6.96f, 9.33f, 37.57f}, {7.75f, 4.88f, 35.15f}, 40.0f},
        {17.50f, {7.17f, 9.69f, 36.86f}, {8.01f, 4.99f, 34.59f}, 40.0f},
        {18.00f, {7.78f, 10.07f, 36.25f}, {8.21f, 5.10f, 34.03f}, 40.0f},
        {18.50f, {8.26f, 10.47f, 35.49f}, {8.22f, 5.21f, 33.41f}, 40.0f},
        {19.00f, {8.34f, 10.86f, 34.67f}, {8.19f, 5.30f, 32.79f}, 40.0f},
        {19.50f, {8.31f, 11.25f, 33.85f}, {8.11f, 5.38f, 32.17f}, 40.0f},
        {20.00f, {8.16f, 11.64f, 33.04f}, {8.03f, 5.44f, 31.55f}, 40.0f},
        {20.50f, {8.04f, 12.00f, 32.26f}, {8.00f, 5.46f, 30.92f}, 40.0f},

        {21.00f, {8.00f, 12.36f, 31.51f}, {8.00f, 5.46f, 30.29f}, 40.0f},
        {21.96f, {7.99f, 13.62f, 30.18f}, {7.99f, 5.47f, 29.08f}, 40.0f},
        {22.92f, {7.99f, 15.44f, 28.87f}, {7.98f, 5.48f, 27.88f}, 40.0f},
        {23.88f, {7.98f, 17.00f, 27.55f}, {7.98f, 5.48f, 26.67f}, 40.0f},
        {24.83f, {7.98f, 17.54f, 26.29f}, {7.98f, 5.49f, 25.46f}, 40.0f},
        {25.79f, {7.98f, 17.75f, 25.05f}, {7.97f, 5.50f, 24.26f}, 40.0f},
        {26.75f, {7.97f, 17.94f, 23.82f}, {7.97f, 5.50f, 23.05f}, 40.0f},
        {27.71f, {7.97f, 18.10f, 22.59f}, {7.97f, 5.51f, 21.85f}, 40.0f},
        {28.67f, {7.97f, 18.24f, 21.36f}, {7.97f, 5.51f, 20.64f}, 40.0f},
        {29.62f, {7.97f, 18.35f, 20.14f}, {7.97f, 5.52f, 19.43f}, 40.0f},
        {30.58f, {7.97f, 18.44f, 18.92f}, {7.97f, 5.52f, 18.23f}, 40.0f},
        {31.54f, {7.97f, 18.49f, 17.70f}, {7.98f, 5.52f, 17.02f}, 40.0f},
        {32.50f, {7.98f, 18.50f, 16.49f}, {7.98f, 5.52f, 15.81f}, 40.0f},

        // CUT:
        {32.50f, {9.18f, 6.02f, 17.81f}, {7.98f, 5.52f, 15.81f}, 50.0f, true},
        {33.38f, {9.18f, 6.02f, 17.81f}, {7.98f, 5.52f, 14.71f}, 50.0f},
        {34.25f, {9.18f, 6.02f, 17.81f}, {7.98f, 5.52f, 13.61f}, 50.0f},
        {35.12f, {9.18f, 6.02f, 17.81f}, {7.98f, 5.52f, 12.51f}, 50.0f},
        {36.00f, {9.18f, 6.02f, 17.81f}, {7.99f, 5.52f, 11.41f}, 50.0f},

        // CUT
        {36.00f, {7.98f, 18.45f, 12.77f}, {7.99f, 5.52f, 11.41f}, 40.0f, true},
        {37.00f, {7.98f, 17.52f, 12.05f}, {7.99f, 5.52f, 10.15f}, 40.0f},
        {38.00f, {7.99f, 15.82f, 11.32f}, {7.99f, 5.51f, 8.89f}, 40.0f},
        {39.00f, {7.99f, 14.74f, 10.32f}, {7.99f, 5.51f, 7.63f}, 40.1f},
        {40.00f, {7.99f, 14.05f, 9.17f}, {8.00f, 5.50f, 6.37f}, 40.7f},
        {41.00f, {7.99f, 13.35f, 8.03f}, {8.00f, 5.49f, 5.11f}, 41.6f},
        {42.00f, {8.00f, 12.19f, 7.09f}, {8.00f, 5.48f, 3.85f}, 42.5f},
        {43.00f, {8.00f, 10.02f, 6.40f}, {8.00f, 5.47f, 2.59f}, 43.8f},
        {44.00f, {8.00f, 8.30f, 5.08f}, {8.00f, 5.45f, 1.34f}, 44.8f},
        {45.00f, {8.00f, 7.87f, 3.76f}, {8.00f, 5.26f, 0.09f}, 45.0f},
        {46.00f, {8.00f, 7.76f, 2.40f}, {8.00f, 4.97f, -1.13f}, 45.0f},
        {47.00f, {8.00f, 7.61f, 1.01f}, {8.00f, 4.60f, -2.33f}, 45.0f},
        {48.00f, {8.00f, 7.41f, -0.04f}, {8.00f, 3.85f, -3.33f}, 43.2f},
        {49.00f, {8.00f, 7.34f, -1.04f}, {8.00f, 3.01f, -4.27f}, 40.5f},
        {50.00f, {8.00f, 6.72f, -2.16f}, {8.00f, 2.18f, -5.22f}, 40.0f},
        {51.00f, {8.00f, 5.87f, -3.37f}, {8.00f, 1.37f, -6.18f}, 40.0f},
        {52.00f, {8.00f, 5.12f, -4.67f}, {8.00f, 0.73f, -7.26f}, 40.0f},
        {53.00f, {8.00f, 4.93f, -6.00f}, {8.00f, 0.60f, -8.50f}, 40.0f},
        {55.00f, {8.00f, 4.93f, -6.00f}, {8.00f, 0.60f, -8.50f}, 40.0f},
    };

    Update(0.0f);
}

bool DemoCamera::IsStill(size_t from, size_t to) const
{
    const KeyFrame &a = m_keyframes[from];
    const KeyFrame &b = m_keyframes[to];
    return glm::all(glm::equal(a.position, b.position)) && glm::all(glm::equal(a.target, b.target));
}

void DemoCamera::Update(float dt)
{
    const size_t count = m_keyframes.size();
    if (count == 0)
        return;

    if (m_playing)
        m_time += dt;

    float duration = m_keyframes.back().time;
    if (m_loop && duration > 0.0f)
        m_time = std::fmod(m_time, duration);
    else
        m_time = std::min(m_time, duration);

    if (count == 1)
    {
        m_position = m_keyframes[0].position;
        m_forward = glm::normalize(m_keyframes[0].target - m_position);
        m_fov = m_keyframes[0].fov;
        Transform();
        return;
    }

    size_t i = 0;
    while (i + 2 < m_keyframes.size() && m_time >= m_keyframes[i + 1].time)
        ++i;

    const KeyFrame &a = m_keyframes[i];
    const KeyFrame &b = m_keyframes[i + 1];

    glm::vec3 position, target;
    float fov;

    if (b.cut || IsStill(i, i + 1))
    {
        position = a.position;
        target = a.target;
        fov = a.fov;
    }
    else
    {
        float span = b.time - a.time;
        float t = span > 0.0f ? std::clamp((m_time - a.time) / span, 0.0f, 1.0f) : 1.0f;

        bool cutAfter = (i + 2 < count) && m_keyframes[i + 2].cut;
        bool easeIn = !a.cut && ((i == 0) || IsStill(i - 1, i));
        bool easeOut = !cutAfter && ((i + 2 >= count) || IsStill(i + 1, i + 2));

        glm::vec3 p0, p3, q0, q3;
        if (a.cut)
        {
            p0 = 2.0f * a.position - b.position;
            q0 = 2.0f * a.target - b.target;
        }
        else if (easeIn)
        {
            p0 = b.position;
            q0 = b.target;
        }
        else
        {
            p0 = m_keyframes[i - 1].position;
            q0 = m_keyframes[i - 1].target;
        }

        if (cutAfter)
        {
            p3 = 2.0f * b.position - a.position;
            q3 = 2.0f * b.target - a.target;
        }
        else if (easeOut)
        {
            p3 = a.position;
            q3 = a.target;
        }
        else
        {
            p3 = m_keyframes[i + 2].position;
            q3 = m_keyframes[i + 2].target;
        }

        position = CatmullRom(p0, a.position, b.position, p3, t);
        target = CatmullRom(q0, a.target, b.target, q3, t);
        fov = glm::mix(a.fov, b.fov, t * t * (3.0f - 2.0f * t));
    }

    glm::vec3 direction = target - position;
    if (glm::dot(direction, direction) > 1e-8f)
        m_forward = glm::normalize(direction);

    m_position = position;
    m_fov = fov;

    Transform();
}

void DemoCamera::Resize(int w, int h)
{
    if (w <= 0 || h <= 0)
        return;
    m_width = w;
    m_height = h;
}

void DemoCamera::Transform()
{
    m_view = glm::lookAt(m_position, m_position + m_forward, m_up);
    m_proj = glm::perspective(glm::radians(m_fov), static_cast<float>(m_width) / static_cast<float>(m_height), m_nearPlane, m_farPlane);
    m_proj[1][1] *= -1.0f;
}
