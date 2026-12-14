#include "Renderer.h"
#include "Check.h"

Renderer::Renderer(HWND hwnd, UINT width, UINT height)
{
    ComPtr<IDXGIFactory4> factory;
    Check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)), "CreateDXGIFactory1");
    CreateDeviceAndQueue(factory.Get());
    CreateSwapChain(factory.Get(), hwnd, width, height);
    CreateFrameResources();
    CreateDepthBuffer(width, height);
    CreateFenceAndEvent();
}

void Renderer::CreateDeviceAndQueue(IDXGIFactory4* factory)
{
    if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device))))
    {
        ComPtr<IDXGIAdapter> warp;
        Check(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp)), "EnumWarpAdapter");
        Check(D3D12CreateDevice(warp.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)), "Create WARP device");
    }

    D3D12_COMMAND_QUEUE_DESC queueDesc{};
    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    Check(device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&queue)), "CreateCommandQueue");
}

void Renderer::CreateSwapChain(IDXGIFactory4* factory, HWND hwnd, UINT width, UINT height)
{
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = width;
    desc.Height = height;
    desc.Format = ColorFormat;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = FrameCount;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ComPtr<IDXGISwapChain1> chain;
    Check(factory->CreateSwapChainForHwnd(queue.Get(), hwnd, &desc, nullptr, nullptr, &chain), "CreateSwapChainForHwnd");
    Check(factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER), "MakeWindowAssociation");
    Check(chain.As(&swapChain), "Query IDXGISwapChain3");
    frameIndex = swapChain->GetCurrentBackBufferIndex();
    viewport = {0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
    scissor = {0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
}

void Renderer::CreateFrameResources()
{
    D3D12_DESCRIPTOR_HEAP_DESC heap{};
    heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    heap.NumDescriptors = FrameCount;
    Check(device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&rtvHeap)), "Create RTV heap");
    auto rtv = rtvHeap->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < FrameCount; ++i)
    {
        auto& frame = frames[i];
        Check(swapChain->GetBuffer(i, IID_PPV_ARGS(&frame.backBuffer)), "GetBuffer");
        frame.rtv = rtv;
        device->CreateRenderTargetView(frame.backBuffer.Get(), nullptr, rtv);
        rtv.ptr += device->GetDescriptorHandleIncrementSize(heap.Type);
        Check(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&frame.allocator)), "CreateCommandAllocator");
    }
    Check(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, frames[frameIndex].allocator.Get(), nullptr,
        IID_PPV_ARGS(&list)), "CreateCommandList");
    Check(list->Close(), "Close initial list");
}

void Renderer::CreateDepthBuffer(UINT width, UINT height)
{
    D3D12_DESCRIPTOR_HEAP_DESC descriptors{};
    descriptors.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    descriptors.NumDescriptors = 1;
    Check(device->CreateDescriptorHeap(&descriptors, IID_PPV_ARGS(&dsvHeap)), "Create DSV heap");

    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    D3D12_RESOURCE_DESC texture{};
    texture.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    texture.Width = width;
    texture.Height = height;
    texture.DepthOrArraySize = texture.MipLevels = 1;
    texture.Format = DXGI_FORMAT_D32_FLOAT;
    texture.SampleDesc.Count = 1;
    texture.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = texture.Format;
    clear.DepthStencil.Depth = 1;
    Check(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &texture,
        D3D12_RESOURCE_STATE_DEPTH_WRITE, &clear, IID_PPV_ARGS(&depthBuffer)), "Create depth buffer");
    device->CreateDepthStencilView(depthBuffer.Get(), nullptr, dsvHeap->GetCPUDescriptorHandleForHeapStart());
}

void Renderer::CreateFenceAndEvent()
{
    Check(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)), "CreateFence");
    fenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    if (!fenceEvent)
        Check(HRESULT_FROM_WIN32(GetLastError()), "CreateEvent");
}

Renderer::~Renderer()
{
    CloseHandle(fenceEvent);
}

void Renderer::Transition(D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after)
{
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = frames[frameIndex].backBuffer.Get();
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    list->ResourceBarrier(1, &barrier);
}

ID3D12GraphicsCommandList* Renderer::BeginFrame()
{
    // On first use the allocator is empty. On reuse, EndFrame has already checked its fence value.
    auto& frame = frames[frameIndex];
    Check(frame.allocator->Reset(), "Reset allocator");
    Check(list->Reset(frame.allocator.Get(), nullptr), "Reset list");
    Transition(D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    list->RSSetViewports(1, &viewport);
    list->RSSetScissorRects(1, &scissor);
    auto depth = dsvHeap->GetCPUDescriptorHandleForHeapStart();
    list->OMSetRenderTargets(1, &frame.rtv, FALSE, &depth);
    list->ClearDepthStencilView(depth, D3D12_CLEAR_FLAG_DEPTH, 1, 0, 0, nullptr);
    const float clearColor[] = {0.0f, 0.2f, 0.4f, 1.0f};
    list->ClearRenderTargetView(frame.rtv, clearColor, 0, nullptr);
    return list.Get();
}

void Renderer::EndFrame()
{
    Transition(D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    Check(list->Close(), "Close frame list");
    ID3D12CommandList* submitted[] = {list.Get()};
    queue->ExecuteCommandLists(1, submitted);
    Check(swapChain->Present(1, 0), "Present");

    // Save this submission's fence value before switching to the next slot.
    Check(queue->Signal(fence.Get(), nextSignal), "Signal frame fence");
    frames[frameIndex].lastSubmission = nextSignal++;

    frameIndex = swapChain->GetCurrentBackBufferIndex();
    WaitForValue(frames[frameIndex].lastSubmission);
}

void Renderer::WaitForValue(UINT64 value)
{
    if (fence->GetCompletedValue() < value)
    {
        Check(fence->SetEventOnCompletion(value, fenceEvent), "SetEventOnCompletion");
        if (WaitForSingleObject(fenceEvent, INFINITE) != WAIT_OBJECT_0)
            Check(HRESULT_FROM_WIN32(GetLastError()), "WaitForSingleObject");
    }
}

void Renderer::WaitForGpu()
{
    const UINT64 value = nextSignal++;
    Check(queue->Signal(fence.Get(), value), "Signal shutdown fence");
    WaitForValue(value);
}
