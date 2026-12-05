
![Static Badge](https://img.shields.io/badge/Platforms-Windows-blue?style=plastic)
[![Build](https://github.com/hjelmw/MyVulkanPlayground/actions/workflows/build.yml/badge.svg)](https://github.com/hjelmw/MyVulkanPlayground/actions/workflows/build.yml)
# MyVulkanPlayground
This repository contains the code and assets for my hobby graphics engine where I experiment with implementing modern rendering techniques and systems. It's written in C++, uses Vulkan for the graphics API and GLSL for shaders. The code is developed based on my own collecetd understanding through personal experience and not simply sourced from a single course 

# Features
In this project I have implemented several systems meant for simplifying interaction with the [Graphics Pipeline](https://en.wikipedia.org/wiki/Graphics_pipeline) and exposed them through an interface I call "Draw Nodes".

There are helpers for handling keyboard/mouse inputs, a render graph for handling automatic resource barriers, bindless resource tables, pipeline management. The base class is overridable and has two functions: Init and Draw. Init is called once on startup while Draw runs once per frame. The entire viewport is additionally rendered through ImGui and you can inspect all textures in real time.

Lastly I also have setup some github actions that build the project and installs the software renderer [lavapipe](https://vulkan.org/user/pages/09.events/vulkanised-2025/T5-Lucas-Fryzek-Igalia.pdf) so that I can do basic validation layer testing on each commit. 

![alt text](screenshots/dev/engine3.png)

# Setup
1. Prerequisites: [Visual Studio](https://visualstudio.microsoft.com/vs/community/), [VulkanSDK](https://vulkan.lunarg.com/) & [Python](https://www.python.org/downloads/)
3. Run `CreateVisualStudioSolution.bat`. It should download all the other required dependencies and create a .sln file
4. Open `MyVulkanPlayground.sln`

**Note:** Make sure your GPU driver supports the vulkan extensions below under Dependencies

## Dependencies
* Vulkan SDK 1.4 (Extensions: `VK_KHR_dynamic_rendering`, `VK_EXT_descriptor_indexing`, `VK_EXT_robustness2`)
* Python3
* Premake5
* GLFW
* GLM
* ImGUI
* TinyOBJLoader
* stbi_image

# Directory
```
├── assets/
├── scripts/
├── shaders/
├── screenshots/
├── source/
│   ├── Main.cpp                           // Entry point
│   ├── SceneSetup.hpp                     // Sets up the models and lights of the demo scene
│   └── VulkanEngine/
│       ├── Core/
│       │   └── VulkanGraphicsEngine.hpp   // The engine. Sets everything up before rendering
│       ├── Draw/
│       │   ├── DrawNodes/                 // All the draw commands
│       │   │   └── Utils/
│       │   ├── SceneRenderer.hpp          // Set up draw order and dependencies
│       │   └── DrawGraph.hpp              // Resolve draw dependencies and handle resource barriers
│       ├── Managers/
│       │   └── Utils/
│       └── Scene/
└── vendor/                                // Third party libraries downloaded by setup script
```

