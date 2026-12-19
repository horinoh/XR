#pragma once

#if defined(XR_USE_GRAPHICS_API_D3D12)
#include "Win.h"

#include <d3d12.h>
#include <winrt/base.h>
#include <dxgi1_6.h>
#include <DirectXColors.h>
#include <DirectXMath.h>
#include <comdef.h>
#include <d3dcompiler.h>

#if __has_include(<DDSTextureLoader.h>)
#include <DDSTextureLoader.h>
#include <ResourceUploadBatch.h>
#include <DirectXHelpers.h>
#endif

#ifdef _DEBUG
#define DX_VERIFY(_X) { const auto Res = (_X); if(FAILED(Res)) { _com_error ComError(Res); LOG(std::data(std::format(L" [ {} ] ", ComError.ErrorMessage()))); __debugbreak(); } }
#else
#define DX_VERIFY(_X) (_X)
#endif

class DX 
{
public:
	static constexpr size_t RoundUp256(const size_t Size) { return (Size + 0xff) & ~0xff; }
private:
	void CreateDxResource(ID3D12Resource** Resource, const UINT Size, const D3D12_HEAP_TYPE HeapType, const D3D12_RESOURCE_STATES ResState, const void* Source = nullptr);

public:
	void CreateDxDefaultResource(ID3D12Resource** Resource, const UINT Size) {
		CreateDxResource(Resource, Size, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON);
	}
	void CreateDxUploadResource(ID3D12Resource** Resource, const UINT Size, const void* Source = nullptr) {
		CreateDxResource(Resource, Size, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ, Source);
	}

	virtual void CreateDxDevice();
	virtual void CreateDxCommandQueue();

	virtual void CreateDxFence();
	virtual void WaitForDxFence(ID3D12CommandQueue* CQ, ID3D12Fence* Fence);

	virtual void CreateDxCommandList() {}

	virtual void CreateDxGeometry() {}

	virtual void CreateDxViewport() {}

	virtual void CreateDxConstantBuffer() {}
	virtual void CreateDxTexture() {}

	virtual void CreateDxRootSignature() {}
	virtual void CreateDxPipelineState() {}

	virtual void CreateDxDescriptorHeap() {}
	virtual void CreateDxTargetView() {}

	virtual void PopulateDxCommandList(const size_t i) {}

	virtual void SubmitDxCommand(const UINT i);

	virtual void DestroyDx();

protected:

	winrt::com_ptr<IDXGIFactory7> DxFactory;
	winrt::com_ptr<IDXGIAdapter1> DxAdapter;
	winrt::com_ptr<ID3D12Device5> DxDevice;
	winrt::com_ptr<ID3D12CommandQueue> DxCommandQueue;

	winrt::com_ptr<ID3D12Fence> DxFence;

	std::vector<winrt::com_ptr<ID3D12CommandAllocator>> DxCommandAllocators;
	std::vector<winrt::com_ptr<ID3D12GraphicsCommandList>> DxCommandLists;

	using DxVertexBuffer = std::pair<winrt::com_ptr<ID3D12Resource>, D3D12_VERTEX_BUFFER_VIEW>;
	using DxIndexBuffer = std::pair<winrt::com_ptr<ID3D12Resource>, D3D12_INDEX_BUFFER_VIEW>;
	using DxIndirectBuffer = std::pair<winrt::com_ptr<ID3D12Resource>, winrt::com_ptr<ID3D12CommandSignature>>;
	std::vector<DxVertexBuffer> DxVertexBuffers;
	std::vector<DxIndexBuffer> DxIndexBuffers;
	std::vector<DxIndirectBuffer> DxIndirectBuffers;

	std::vector<D3D12_VIEWPORT> DxViewports;
	std::vector<D3D12_RECT> DxScissorRects;

	std::vector<winrt::com_ptr<ID3D12Resource>> DxConstantBuffers;
	std::vector<winrt::com_ptr<ID3D12Resource>> DxTextures;
	std::vector<D3D12_STATIC_SAMPLER_DESC1> DxStaticSamplerDescs;

	std::vector<winrt::com_ptr<ID3D12RootSignature>> DxRootSignatures;

	std::vector<winrt::com_ptr<ID3D12PipelineState>> DxPipelineStates;

	std::vector<winrt::com_ptr<ID3D12DescriptorHeap>> DxRtvHeaps;
	std::vector<winrt::com_ptr<ID3D12DescriptorHeap>> DxDsvHeaps;
	std::vector<winrt::com_ptr<ID3D12DescriptorHeap>> DxCbvSrvUavHeaps;
};
#endif