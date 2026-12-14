#include "Window.h"
#include "Renderer.h"
#include "MeshModel.h"
#include <exception>
#include <shellapi.h>

static std::filesystem::path GetModelPath()
{
    int count = 0;
    auto args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args)
        throw std::runtime_error("Cannot read command line");
    std::filesystem::path path;
    if (count > 1)
        path = args[1];
    LocalFree(args);
    if (!path.empty())
        return path;

    wchar_t exe[32768];
    DWORD length = GetModuleFileNameW(nullptr, exe, _countof(exe));
    if (!length || length == _countof(exe))
        throw std::runtime_error("Cannot locate executable");
    return std::filesystem::path(exe).parent_path() / L"asset/models/Cube.fbx";
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
    try
    {
        Window window(instance);
        Renderer renderer(window.Handle(), Window::Width, Window::Height);
        MeshModel model(renderer.Device(), Renderer::ColorFormat,
            static_cast<float>(Window::Width) / Window::Height, FbxLoader::Load(GetModelPath()));

        try
        {
            while (window.ProcessMessages())
            {
                auto* commandList = renderer.BeginFrame();
                model.Draw(commandList);
                renderer.EndFrame();
            }
        }
        catch (...)
        {
            renderer.WaitForGpu();
            throw;
        }
        // Keep the model and renderer alive until all submitted draws finish.
        renderer.WaitForGpu();
    }
    catch (const std::exception& error)
    {
        MessageBoxA(nullptr, error.what(), "Crystal Engine - Error", MB_OK | MB_ICONERROR);
        return 1;
    }
    return 0;
}
