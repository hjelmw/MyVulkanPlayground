#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <iostream>
#include <string>

#if defined(_WIN32)
#include <crtdbg.h>
#endif

struct SEngineConfig
{
	int      m_MaxFrames     = -1;   // > 0 means render N frames then exit. Used by CI/CD
	uint32_t m_WindowWidth   = 1920; // Initial window/render resolution
	uint32_t m_WindowHeight  = 1080;

	bool        m_EnableValidation = false;
	std::string m_GpuName;
};

inline SEngineConfig& GetEngineConfig()
{
	static SEngineConfig s_Config;
	return s_Config;
}

// Disable the windows popup "Error Occured!". Used for CI/CD mode
inline void DisableCrashDialogs()
{
#if defined(_WIN32)
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
	_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
	_CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
#endif

	// Prints the exception message to stderr and exits with code 1. Used for CI/CD
	std::set_terminate([]()
	{
		if (std::exception_ptr currentException = std::current_exception())
		{
			try
			{
				std::rethrow_exception(currentException);
			}
			catch (const std::exception& exception)
			{
				std::cout << std::flush;
				std::fprintf(stderr, "Fatal error (uncaught exception): %s\n", exception.what());
			}
			catch (...)
			{
				std::cout << std::flush;
				std::fprintf(stderr, "Fatal error (uncaught exception of unknown type)\n");
			}
		}
		std::cout << std::flush;
		std::fflush(stderr);
		std::_Exit(1);
	});
}

// Usage: VulkanEngine.exe [--frames N] [--resolution WxH] [--vulkan-validation [true|false]] [--gpu-name NAME]
// --frames            renders N frames and then exits (used by CI to check for validation errors).
// --resolution        sets the initial window/render resolution, e.g. 1280x720 (default 1920x1080).
// --vulkan-validation enables the Vulkan validation layers. Bare flag means true. Off by default, premake enables it for Debug.
// --gpu-name          picks the physical device whose name contains NAME, case-insensitive (e.g. nvidia, lavapipe).
inline void ParseCommandLine(int argc, char** argv)
{
	SEngineConfig& config = GetEngineConfig();
	for (int i = 1; i < argc; ++i)
	{
		if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc)
		{
			config.m_MaxFrames = std::atoi(argv[++i]);
			if (config.m_MaxFrames >= 0)
			{
				DisableCrashDialogs(); // Non-interactive run (CI), never wait for someone to click a dialog
			}
		}
		else if (std::strcmp(argv[i], "--vulkan-validation") == 0)
		{
			config.m_EnableValidation = true;
			// Optional explicit value, e.g. --vulkan-validation false
			if (i + 1 < argc && std::strncmp(argv[i + 1], "--", 2) != 0)
			{
				const char* value = argv[++i];
				config.m_EnableValidation = !(std::strcmp(value, "false") == 0 || std::strcmp(value, "0") == 0);
			}
		}
		else if (std::strcmp(argv[i], "--gpu-name") == 0 && i + 1 < argc)
		{
			config.m_GpuName = argv[++i];
		}
		else if (std::strcmp(argv[i], "--resolution") == 0 && i + 1 < argc)
		{
			unsigned int width = 0, height = 0;
			if (sscanf_s(argv[++i], "%ux%u", &width, &height) == 2 && width > 0 && height > 0)
			{
				config.m_WindowWidth  = width;
				config.m_WindowHeight = height;
			}
			else
			{
				std::fprintf(stderr, "Ignoring invalid --resolution '%s' (expected WxH, e.g. 1280x720)\n", argv[i]);
			}
		}
	}
}
