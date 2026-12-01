#pragma once
#include <filesystem>

struct GLFWwindow;

namespace PresentationSmoke
{
    // Explicit opt-in only; the caller must select a new isolated profile before initialization.
    int Run(GLFWwindow* window, const std::filesystem::path& output);
} // namespace PresentationSmoke
