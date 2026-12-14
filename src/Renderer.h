#pragma once
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

class Renderer
{
public:
    static constexpr DXGI_FORMAT ColorFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
    Renderer(HWND hwnd, UINT width, UINT height);
    ~Renderer();
    ID3D12Device* Device() const { return device.Get(); }
    ID3D12GraphicsCommandList* BeginFrame();
    void EndFrame();
    void WaitForGpu();
private:
    template<class T> using ComPtr = Microsoft::WRL::ComPtr<T>;
    struct FrameSlot
    {
        ComPtr<ID3D12CommandAllocator> allocator;
        ComPtr<ID3D12Resource> backBuffer;
        D3D12_CPU_DESCRIPTOR_HANDLE rtv{};
        UINT64 lastSubmission = 0;
    };
    void CreateDeviceAndQueue(IDXGIFactory4* factory);
    void CreateSwapChain(IDXGIFactory4* factory, HWND hwnd, UINT width, UINT height);
    void CreateFrameResources();
    void CreateDepthBuffer(UINT width, UINT height);
    void CreateFenceAndEvent();

    void Transition(D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);
    void WaitForValue(UINT64 value);

    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<IDXGISwapChain3> swapChain;
    ComPtr<ID3D12DescriptorHeap> rtvHeap;
    ComPtr<ID3D12DescriptorHeap> dsvHeap;
    ComPtr<ID3D12Resource> depthBuffer;
    static constexpr UINT FrameCount = 2;
    FrameSlot frames[FrameCount];
    UINT frameIndex = 0;
    ComPtr<ID3D12GraphicsCommandList> list;
    D3D12_VIEWPORT viewport{};
    D3D12_RECT scissor{};
    ComPtr<ID3D12Fence> fence;
    UINT64 nextSignal = 1;
    HANDLE fenceEvent = nullptr;
};
