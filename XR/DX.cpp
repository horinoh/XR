#include "DX.h"

#if defined(XR_USE_GRAPHICS_API_D3D12)
#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#ifdef _DEBUG
#pragma comment(lib, "runtimeobject.lib")
#endif

void DX::CreateDxResource(ID3D12Resource** Resource,
	const D3D12_RESOURCE_DIMENSION Dimension, const UINT64 Width, const UINT Height, const DXGI_FORMAT Format, const D3D12_TEXTURE_LAYOUT Layout, const D3D12_RESOURCE_FLAGS Flags,
	const D3D12_HEAP_TYPE HeapType, 
	const D3D12_RESOURCE_STATES ResState, const void* Source)
{
	const D3D12_RESOURCE_DESC RD = {
		.Dimension = Dimension,
		.Alignment = 0,
		.Width = Width, .Height = Height,
		.DepthOrArraySize = 1, .MipLevels = 1,
		.Format = Format,
		.SampleDesc = DXGI_SAMPLE_DESC({ .Count = 1, .Quality = 0 }),
		.Layout = Layout,
		.Flags = Flags
	};
	const D3D12_HEAP_PROPERTIES HP = {
		.Type = HeapType,
		.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
		.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN,
		.CreationNodeMask = 0, .VisibleNodeMask = 0
	};
	DX_VERIFY(DxDevice->CreateCommittedResource(&HP, D3D12_HEAP_FLAG_NONE, &RD, ResState, nullptr, IID_PPV_ARGS(Resource)));

	if (nullptr != Source) {
		BYTE* Mapped;
		DX_VERIFY((*Resource)->Map(0, nullptr, reinterpret_cast<void**>(&Mapped))); {
			std::memcpy(Mapped, Source, Width);
		} (*Resource)->Unmap(0, nullptr);
	}
}
void DX::CreateDxResource(ID3D12Resource** Resource,
	const D3D12_RESOURCE_DIMENSION Dimension, const UINT64 Width, const UINT Height, const D3D12_CLEAR_VALUE& ClearValue, const D3D12_TEXTURE_LAYOUT Layout, const D3D12_RESOURCE_FLAGS Flags,
	const D3D12_HEAP_TYPE HeapType,
	const D3D12_RESOURCE_STATES ResState) 
{
	const D3D12_RESOURCE_DESC RD = {
		.Dimension = Dimension,
		.Alignment = 0,
		.Width = Width, .Height = Height,
		.DepthOrArraySize = 1, .MipLevels = 1,
		.Format = ClearValue.Format,
		.SampleDesc = DXGI_SAMPLE_DESC({ .Count = 1, .Quality = 0 }),
		.Layout = Layout,
		.Flags = Flags
	};
	const D3D12_HEAP_PROPERTIES HP = {
		.Type = HeapType,
		.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
		.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN,
		.CreationNodeMask = 0, .VisibleNodeMask = 0
	};
	DX_VERIFY(DxDevice->CreateCommittedResource(&HP, D3D12_HEAP_FLAG_NONE, &RD, ResState, &ClearValue, IID_PPV_ARGS(Resource)));
}

void DX::CreateDxDevice()
{
#ifdef _DEBUG
	winrt::com_ptr<ID3D12Debug> Debug;
	DX_VERIFY(D3D12GetDebugInterface(__uuidof(Debug), Debug.put_void()));
	Debug->EnableDebugLayer();
#endif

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

#ifdef _DEBUG
	winrt::com_ptr<ID3D12InfoQueue> InfoQueue;
	DX_VERIFY(DxDevice->QueryInterface(IID_PPV_ARGS(&InfoQueue)));
	auto InfoQueue1 = InfoQueue.as<ID3D12InfoQueue1>();
	if (InfoQueue1 != nullptr) {
		DX_VERIFY(InfoQueue1->RegisterMessageCallback(&DX::OnDxDebugMessage, D3D12_MESSAGE_CALLBACK_FLAG_NONE, nullptr, &CallbackCookie));
	}
#endif

	// ジオメトリシェーダー以外で SV_ViewportArrayIndex を使用できるかチェック
	D3D12_FEATURE_DATA_D3D12_OPTIONS FDO = {};
	DX_VERIFY(DxDevice->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &FDO, sizeof(FDO)));
	assert(FDO.VPAndRTArrayIndexFromAnyShaderFeedingRasterizerSupportedWithoutGSEmulation && "VPAndRTArrayIndexFromAnyShaderFeedingRasterizerSupportedWithoutGSEmulation がサポートされていません");
}
void DX::CreateDxCommandQueue(D3D12_COMMAND_LIST_TYPE Type) {
	const D3D12_COMMAND_QUEUE_DESC CQD = {
		.Type = Type,
		.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL,
		.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
		.NodeMask = 0
	};
	auto& CQ = DxCommandQueues.emplace_back();
	DX_VERIFY(DxDevice->CreateCommandQueue(&CQD, __uuidof(CQ), CQ.put_void()));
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

void DX::SubmitDxCommand(const UINT i)
{
	const std::array CLs = { static_cast<ID3D12CommandList*>(DxCommandLists[i].get()) };
	DxCommandQueues[0]->ExecuteCommandLists(static_cast<const UINT>(std::size(CLs)), std::data(CLs));
}
void DX::DestroyDx()
{
	for (auto& i : DxCbvSrvUavHeaps) {
		i = nullptr;
	}
	DxCbvSrvUavHeaps.clear();
	
	for (auto& i : DxDsvHeaps) {
		i = nullptr;
	}
	DxDsvHeaps.clear();
	
	for (auto& i : DxRtvHeaps) {
		i = nullptr;
	}
	DxRtvHeaps.clear();
	
	for (auto& i : DxPipelineStates) {
		i = nullptr;
	}
	DxPipelineStates.clear();
	
	for (auto& i : DxRootSignatures) {
		i = nullptr;
	}
	DxRootSignatures.clear();
	
	for (auto& i : DxUnorderedAccessBuffers) {
		i = nullptr;
	}
	DxUnorderedAccessBuffers.clear();
	
	DxStaticSamplerDescs.clear();
	
	for (auto& i : DxTextures) {
		i = nullptr;
	}
	DxTextures.clear();
	
	for (auto& i : DxConstantBuffers) {
		i = nullptr;
	}
	DxConstantBuffers.clear();
	
	DxScissorRects.clear();
	DxViewports.clear();
	
	for (auto& i : DxIndirectBuffers) {
		i.first = nullptr;
	}
	DxIndirectBuffers.clear();
	
	for (auto& i : DxIndexBuffers) {
		i.first = nullptr;
	}
	DxIndexBuffers.clear();

	for (auto& i : DxVertexBuffers) {
		i.first = nullptr;
	}
	DxVertexBuffers.clear();
	
	for (auto& i : DxCommandLists) {
		i = nullptr;
	}
	DxCommandLists.clear();
	
	for (auto& i : DxCommandAllocators) {
		i = nullptr;
	}
	DxCommandAllocators.clear();
	
	DxFence = nullptr;

	for (auto& i : DxDepthImages) {
		i = nullptr;
	}
	DxDepthImages.clear();

	for(auto& i : DxCommandQueues){
		i = nullptr;
	}
	DxCommandQueues.clear();

#ifdef _DEBUG
	winrt::com_ptr<ID3D12InfoQueue> InfoQueue;
	DX_VERIFY(DxDevice->QueryInterface(IID_PPV_ARGS(&InfoQueue)));
	auto InfoQueue1 = InfoQueue.as<ID3D12InfoQueue1>();
	if (InfoQueue1 != nullptr) {
		DX_VERIFY(InfoQueue1->UnregisterMessageCallback(CallbackCookie));
	}
#endif

	DxDevice = nullptr;
	DxAdapter = nullptr;
	DxFactory = nullptr;
}

#endif