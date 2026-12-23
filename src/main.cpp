#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <iostream>

#ifdef _WIN32
// Ask NVIDIA Optimus / AMD PowerXpress laptops to prefer the discrete GPU.
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace {

void glfw_error_callback(int error, const char* description) {
    std::cerr << "GLFW error (" << error << "): " << description << '\n';
}

void framebuffer_size_callback(GLFWwindow* /*window*/, int width, int height) {
    glViewport(0, 0, width, height);
}

const char* gl_string(GLenum name) {
    const GLubyte* value = glGetString(name);
    return value != nullptr ? reinterpret_cast<const char*>(value) : "unknown";
}

}  // namespace

int main() {
    glfwSetErrorCallback(glfw_error_callback);

    if (glfwInit() != GLFW_TRUE) {
        std::cerr << "Failed to initialize GLFW\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "Mini OpenGL Renderer", nullptr, nullptr);
    if (window == nullptr) {
        std::cerr << "Failed to create an OpenGL 4.6 Core context. "
                     "This project does not fall back to an older OpenGL version.\n";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSwapInterval(1);

    const int glad_version = gladLoadGL(glfwGetProcAddress);
    if (glad_version == 0) {
        std::cerr << "Failed to initialize GLAD\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    GLint major = 0;
    GLint minor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);

    std::cout << "OpenGL Version : " << gl_string(GL_VERSION) << '\n';
    std::cout << "GPU Vendor     : " << gl_string(GL_VENDOR) << '\n';
    std::cout << "GPU Renderer   : " << gl_string(GL_RENDERER) << '\n';
    std::cout << "GLSL Version   : " << gl_string(GL_SHADING_LANGUAGE_VERSION) << '\n';
    std::cout << "GLAD loaded    : " << GLAD_VERSION_MAJOR(glad_version) << '.'
              << GLAD_VERSION_MINOR(glad_version) << '\n';
    std::cout << "GLM Version    : " << GLM_VERSION_MAJOR << '.' << GLM_VERSION_MINOR << '.'
              << GLM_VERSION_PATCH << '\n';
    std::cout.flush();

    if (major < 4 || (major == 4 && minor < 6)) {
        std::cerr << "OpenGL 4.6 is required, but the created context is " << major << '.' << minor
                  << '\n';
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    int framebuffer_width = 0;
    int framebuffer_height = 0;
    glfwGetFramebufferSize(window, &framebuffer_width, &framebuffer_height);
    glViewport(0, 0, framebuffer_width, framebuffer_height);
    glClearColor(0.12f, 0.18f, 0.24f, 1.0f);

    while (glfwWindowShouldClose(window) == GLFW_FALSE) {
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }

        glClear(GL_COLOR_BUFFER_BIT);
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
