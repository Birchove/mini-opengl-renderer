# Mini OpenGL Renderer — Development Guidelines

## Project

A modern C++ OpenGL renderer for learning and experimenting
with real-time graphics programming.

## Technology Constraints

- C++20
- OpenGL 4.6 Core Profile
- GLSL 4.60
- GLFW 3.5.1
- GLAD 2
- GLM
- stb_image
- CMake FetchContent

## Graphics Constraints

- No Fixed Function Pipeline.
- Use DSA for new OpenGL resource configuration.
- Keep GPU resource ownership explicit.
- OpenGL resources must be destroyed before Context destruction.
- GPU-owning classes should use RAII.
- GPU-owning classes should prohibit copying and support safe moves.

## Architecture

- src/core/: Basic CPU-side components.
- src/graphics/: GPU resources and graphics-related classes.
- src/main.cpp: Application entry and current rendering flow.
- shaders/: GLSL source files.
- assets/: Models and textures.
- learning_notes/: Learning documentation.

## Code Principles

- Prefer incremental modifications.
- Preserve existing functionality.
- Avoid unnecessary abstraction.
- Do not introduce Renderer, ResourceManager,
  SceneManager or ECS without a concrete requirement.
- Keep interfaces small and explicit.
- Avoid unrelated refactoring.
- Use descriptive names and consistent formatting.

## Development Workflow

For each implementation step:

1. Explain the design and affected files.
2. Make the smallest necessary changes.
3. Build and run the project.
4. Verify existing functionality.
5. Proceed only after the current step is complete.

## Build Verification

Target: MSVC x64.

Both Debug and Release configurations should compile successfully.

OpenGL 4.6 Context creation failure must be reported.
Do not silently downgrade the OpenGL version.