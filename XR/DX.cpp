#include "DX.h"

#if defined(XR_USE_GRAPHICS_API_D3D12)
#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")

void DX::CreateDxDevice()
{
	// アダプタ (GPU) の列挙
	DX_VERIFY(CreateDXGIFactory2(0, __uuidof(DxFactory), DxFactory.put_void()));
	std::vector<DXGI_ADAPTER_DESC1> AdapterDescs;
	for (UINT i = 0; DXGI_ERROR_NOT_FOUND != DxFactory->EnumAdapters1(i, DxAdapter.put()); ++i) {
		DX_VERIFY(DxAdapter->GetDesc1(&AdapterDescs.emplace_back()));
		DxAdapter = nullptr;
	}
	// (ここでは) 最大メモリのアダプタを選択
	const auto Index = static_cast<UINT>(std::distance(std::begin(AdapterDescs), std::ranges::max_element(AdapterDescs, 
		[](const DXGI_ADAPTER_DESC1& lhs, const DXGI_ADAPTER_DESC1& rhs) {
			return lhs.DedicatedSystemMemory > rhs.DedicatedSystemMemory;
		})
	));
	DX_VERIFY(DxFactory->EnumAdapters1(Index, DxAdapter.put()));

	DX_VERIFY(D3D12CreateDevice(DxAdapter.get(), D3D_FEATURE_LEVEL_12_2, __uuidof(DxDevice), DxDevice.put_void()));
	LOGA("[D3D12CreateDevice]\n");
}
void DX::CreateDxCommandQueue() 
{
	constexpr D3D12_COMMAND_QUEUE_DESC CQD = {
		.Type = D3D12_COMMAND_LIST_TYPE_DIRECT,
		.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL,
		.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
		.NodeMask = 0
	};
	DX_VERIFY(DxDevice->CreateCommandQueue(&CQD, __uuidof(DxCommandQueue), DxCommandQueue.put_void()));
	LOGA("[CreateCommandQueue]\n");
}

void DX::CreateDxFence() 
{
	DX_VERIFY(DxDevice->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(DxFence), DxFence.put_void()));
}
void DX::WaitForDxFence(ID3D12CommandQueue* CQ, ID3D12Fence* Fence) 
{
	auto Value = Fence->GetCompletedValue();
	++Value;
	DX_VERIFY(CQ->Signal(Fence, Value));
	if (Fence->GetCompletedValue() < Value) {
		auto hEvent = CreateEventEx(nullptr, nullptr, 0, EVENT_ALL_ACCESS);
		if (nullptr != hEvent) [[likely]] {
			DX_VERIFY(DxFence->SetEventOnCompletion(Value, hEvent));
			WaitForSingleObject(hEvent, INFINITE);
			CloseHandle(hEvent);
		}
	}
}

void DX::CreateDxCommandList(const UINT Count)
{
	auto& CA = DxCommandAllocators.emplace_back();
	DX_VERIFY(DxDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(CA), CA.put_void()));

	for (UINT i = 0; i < Count; ++i) {
		auto& CL = DxCommandLists.emplace_back();
		DX_VERIFY(DxDevice->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, CA.get(), nullptr, __uuidof(CL), CL.put_void()));
		DX_VERIFY(CL->Close());
	}
}

void DX::CreateDxViewport(const FLOAT Width, const FLOAT Height, const FLOAT MinDepth, const FLOAT MaxDepth)
{
	const auto HalfWidth = Width * 0.5f;
	DxViewports.emplace_back(D3D12_VIEWPORT({ .TopLeftX = 0.0f, .TopLeftY = 0.0f, .Width = HalfWidth, .Height = Height, .MinDepth = MinDepth, .MaxDepth = MaxDepth }));
	DxViewports.emplace_back(D3D12_VIEWPORT({ .TopLeftX = HalfWidth, .TopLeftY = 0.0f, .Width = HalfWidth, .Height = Height, .MinDepth = MinDepth, .MaxDepth = MaxDepth }));

	DxScissorRects.emplace_back(D3D12_RECT({ .left = 0, .top = 0, .right = static_cast<LONG>(HalfWidth), .bottom = static_cast<LONG>(Height) }));
	DxScissorRects.emplace_back(D3D12_RECT({ .left = static_cast<LONG>(HalfWidth), .top = 0, .right = static_cast<LONG>(Width), .bottom = static_cast<LONG>(Height) }));
}
void DX::SubmitDxCommand(const UINT i)
{
	const std::array CLs = { static_cast<ID3D12CommandList*>(DxCommandLists[i].get()) };
	DxCommandQueue->ExecuteCommandLists(static_cast<UINT>(std::size(CLs)), std::data(CLs));
}
#endif