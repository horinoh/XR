#pragma once

#if defined(XR_USE_GRAPHICS_API_D3D12)
#include "Win.h"

#include <d3d12.h>
#include <winrt/base.h>
#include <dxgi1_6.h>
#include <DirectXColors.h>
#include <comdef.h>

#ifdef _DEBUG
#define DX_VERIFY(_X) { const auto Res = (_X); if(FAILED(Res)) { _com_error ComError(Res); LOG(std::data(std::format(L" [ {} ] ", ComError.ErrorMessage()))); __debugbreak(); } }
#else
#define DX_VERIFY(_X) (_X)
#endif

class DX 
{
public:
	virtual void CreateDxDevice();
	virtual void CreateDxCommandQueue();

	virtual void CreateDxFence();
	virtual void WaitForDxFence(ID3D12CommandQueue* CQ, ID3D12Fence* Fence);

	virtual void CreateDxCommandList(const UINT Count);

	virtual void CreateDxViewport(const FLOAT Width, const FLOAT Height, const FLOAT MinDepth = 0.0f, const FLOAT MaxDepth = 1.0f);

	virtual void CreateDxDescriptorHeap() {}
	virtual void CreateDxTargetView() {}

	virtual void PopulateDxCommandList(const size_t i) {}

	virtual void SubmitDxCommand(const UINT i);

protected:

	winrt::com_ptr<IDXGIFactory7> DxFactory;
	winrt::com_ptr<IDXGIAdapter1> DxAdapter;
	winrt::com_ptr<ID3D12Device5> DxDevice;
	winrt::com_ptr<ID3D12CommandQueue> DxCommandQueue;

	winrt::com_ptr<ID3D12Fence> DxFence;

	std::vector<winrt::com_ptr<ID3D12CommandAllocator>> DxCommandAllocators;
	std::vector<winrt::com_ptr<ID3D12GraphicsCommandList>> DxCommandLists;

	std::vector<winrt::com_ptr<ID3D12DescriptorHeap>> RtvHeaps;
	std::vector<winrt::com_ptr<ID3D12DescriptorHeap>> DsvHeaps;
	std::vector<winrt::com_ptr<ID3D12DescriptorHeap>> CbvSrvUavHeaps;

	std::vector<D3D12_VIEWPORT> DxViewports;
	std::vector<D3D12_RECT> DxScissorRects;
};
#endif