-- The engine. It knows nothing of the harness or of any game: no path below
-- names Sandbox/. Games live in their own repositories and link this project.
group "Core"

project "Cubit"
    location "."
    kind "SharedLib"
    language "C++"
    cppdialect "C++20"

    targetdir ("../bin/" .. outputdir .. "/%{prj.name}")
    objdir ("../bin-int/" .. outputdir .. "/%{prj.name}")

    pchheader "cub.h"
    pchsource "src/cub.cpp"

    files
    {
        "include/**.h",
        "src/**.h",
        "src/**.cpp"
    }

    includedirs
    {
        "include",
        "src",
        "../vendor/GLFW/include",
        "../vendor/GLAD/include",
        "../vendor/GLM",
        "../vendor/ENet/include",
        "../vendor/stb",

        -- AudioEngine.cpp only. No public header may include from here.
        "../vendor/miniaudio"
    }

    links
    {
        "GLFW",
        "GLAD",
        "opengl32",
        "ENet",
        "ws2_32",
        "winmm",
        "miniaudio",

        -- MiniDumpWriteDump and the stack walk in CrashHandler.
        "dbghelp"
    }

    defines
    {
        "CB_PLATFORM_WINDOWS",
        "CB_BUILD_DLL",
        "GLFW_INCLUDE_NONE"
    }

    filter "system:windows"
        systemversion "latest"

    filter "configurations:Debug"
        defines "CB_DEBUG"
        symbols "On"

    filter "configurations:Release"
        defines "CB_RELEASE"
        optimize "On"

    filter "configurations:Dist"
        defines "CB_DIST"
        optimize "On"
