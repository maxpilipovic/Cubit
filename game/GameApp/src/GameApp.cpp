#include "Cubit/Cubit.h"
#include "Cubit/Voxel/SkyLight.h"
#include "Cubit/Voxel/TerrainGen.h"
#include "Cubit/Voxel/VoxLoader.h"

#include "GameSettings.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

//Rubble & Rule: a turn-based conquest game on a destructible voxel world.
//
//An empty shell for now. It generates a map and shows it from above, so the game
//has a window to build on. The strategy camera, picking and click-to-explode
//(Phase 0 in docs/engine-todo.md) start from here.
namespace
{
    //The medium map size from the design. Small is 192x48x192, large 320x64x320.
    const glm::ivec3 DefaultMapSize{ 256, 64, 256 };

    CubitGame::GameSettings LoadSettings(const std::string& overrides,
        std::vector<std::string>& warnings)
    {
        CubitGame::GameSettings settings;

        try
        {
            const std::optional<SettingsFile> file =
                SettingsFile::Load(CubitGame::SettingsFileName);

            if (file)
            {
                CubitGame::Apply(*file, settings, warnings);
            }
            else
            {
                std::ofstream out(CubitGame::SettingsFileName, std::ios::binary);
                out << CubitGame::DefaultFileText();
                if (!out)
                    warnings.push_back(std::string("Could not write ") +
                        CubitGame::SettingsFileName + "; running with the defaults");
            }
        }
        catch (const std::exception& error)
        {
            warnings.push_back(std::string(error.what()) + "; running with the defaults");
        }

        CubitGame::Apply(SettingsFile::Parse(overrides), settings, warnings);
        return settings;
    }

    //Generates the match's world from a seed. Every match gets a fresh one.
    World GenerateWorld(const glm::ivec3& size, unsigned seed)
    {
        TerrainConfig config;
        config.Size = size;
        config.Seed = seed;

        World world = BuildWorld(TerrainGen::Generate(config));
        SkyLight::PropagateAll(world);
        return world;
    }
}

//Draws the generated board from a fixed overview. Replaced by the strategy
//camera in Phase 0.
class BoardLayer final : public Layer
{
public:
    BoardLayer(unsigned seed, float fieldOfView, float aspectRatio)
        : m_World(GenerateWorld(DefaultMapSize, seed)),
          m_FieldOfView(fieldOfView),
          m_Camera(fieldOfView, aspectRatio, NearClip, FarClip)
    {
        CB_INFO("Generated a " + std::to_string(m_World.GetWidth()) + "x" +
            std::to_string(m_World.GetHeight()) + "x" + std::to_string(m_World.GetDepth()) +
            " map from seed " + std::to_string(seed));

        AimAtWholeBoard();
    }

    void OnRender(float alpha) override
    {
        (void)alpha;
        m_Scene.Update(m_World);
        m_Scene.Render(m_Camera, glm::vec3(0.0f), FogColor, 0.0f);
    }

    void OnEvent(Event& event) override
    {
        EventDispatcher dispatcher(event);
        dispatcher.Dispatch<FramebufferResizeEvent>(
            [this](FramebufferResizeEvent& resize)
            {
                if (resize.GetWidth() > 0 && resize.GetHeight() > 0)
                    m_Camera.SetProjection(m_FieldOfView,
                        static_cast<float>(resize.GetWidth()) / static_cast<float>(resize.GetHeight()),
                        NearClip, FarClip);
                return false;
            });
    }

private:
    //A strategy view looks from hundreds of blocks away, so the near plane sits
    //further out than a first-person camera's to keep depth precision.
    static constexpr float NearClip = 1.0f;
    static constexpr float FarClip = 2000.0f;
    static constexpr float OverviewPitch = 55.0f;
    static constexpr glm::vec3 FogColor{ 0.5f, 0.6f, 0.7f };

    //Looks down at the map's centre from the south, far enough back that the
    //whole board is in view.
    void AimAtWholeBoard()
    {
        const glm::vec3 centre(m_World.GetWidth() * 0.5f, 16.0f, m_World.GetDepth() * 0.5f);
        const float distance = static_cast<float>(std::max(m_World.GetWidth(), m_World.GetDepth())) * 1.1f;
        const float pitch = glm::radians(OverviewPitch);

        m_Camera.SetPosition(centre +
            glm::vec3(0.0f, distance * std::sin(pitch), distance * std::cos(pitch)));
        m_Camera.SetRotation(-90.0f, -OverviewPitch);
    }

    World m_World;
    WorldScene m_Scene;
    float m_FieldOfView;
    PerspectiveCamera m_Camera;
};

class GameApplication final : public Application
{
public:
    GameApplication(unsigned seed, const CubitGame::GameSettings& settings,
        const std::vector<std::string>& settingsWarnings)
        : Application(WindowProperties{ "Rubble & Rule",
            static_cast<std::uint32_t>(settings.WindowWidth),
            static_cast<std::uint32_t>(settings.WindowHeight) })
    {
        //Logged here rather than where they were found: the settings are read
        //before the application exists, and the logger with it.
        for (const std::string& warning : settingsWarnings)
            CB_WARN(warning);

        const std::uint32_t width = GetWindow().GetFramebufferWidth();
        const std::uint32_t height = GetWindow().GetFramebufferHeight();

        CB_INFO(CubitGame::Describe(settings) + " (framebuffer " +
            std::to_string(width) + "x" + std::to_string(height) + ")");

        //The aspect of the window that was really created. Nothing sends a
        //resize at startup.
        const float aspectRatio = height > 0
            ? static_cast<float>(width) / static_cast<float>(height)
            : 16.0f / 9.0f;

        PushLayer(std::make_unique<BoardLayer>(seed, settings.FieldOfView, aspectRatio));
    }
};

int main(int argc, char** argv)
{
    //First, before the logger or the crash handler opens anything: every path
    //after this is beside the executable, wherever the game was started from.
    EnterExecutableDirectory();

    CrashHandler::Install("Game");
    Logger::OpenFile("Game");

    //--seed picks the map; otherwise every launch gets the same one, which
    //keeps screenshots comparable until match setup exists.
    unsigned seed = 1337;
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "--seed" && i + 1 < argc)
            seed = static_cast<unsigned>(std::strtoul(argv[++i], nullptr, 10));

    std::vector<std::string> warnings;
    const CubitGame::GameSettings settings =
        LoadSettings(CubitGame::FlagOverrides(argc, argv), warnings);

    try
    {
        GameApplication app(seed, settings, warnings);
        app.Run();
    }
    catch (const std::exception& error)
    {
        CB_CRITICAL(std::string("Fatal: ") + error.what());
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
