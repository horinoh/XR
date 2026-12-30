#pragma once

#include "Resource.h"

#if defined(XR_USE_GRAPHICS_API_D3D12)
# include<filesystem>

#include "..\DX.h"
#endif
#include "..\OpenXR.h"
#include "..\SRD.h"

class XRDX : public OpenXR
#ifdef USE_SRD
	, public SRD
#endif
#if defined(XR_USE_GRAPHICS_API_D3D12)
	, public DX
#endif
{
public:
	XRDX() : OpenXR()
#ifdef USE_SRD
		, SRD()
#endif
#if defined(XR_USE_GRAPHICS_API_D3D12)
		, DX()
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
		, VK()
#endif
	{}

protected:
	struct ConstantBuffer
	{
		ID3D12Resource* ViewProj = nullptr;	// フレーム毎 CBV b0 (ViewProj)
		ID3D12Resource* World = nullptr;	// オブジェクト毎 CBV b1 (World)
	};
	std::vector<ConstantBuffer> ConstantBuffers;

public:
	virtual void CreateXrDepthImages() override {
		auto Width = std::ranges::fold_left(XrConfigurationViews, 0, [](uint32_t sum, const XrViewConfigurationView& rhs) { return sum + rhs.recommendedImageRectWidth; });
		auto Height = XrConfigurationViews[0].recommendedImageRectHeight;

		constexpr auto ClearValue = D3D12_CLEAR_VALUE({ 
			.Format = DXGI_FORMAT_D24_UNORM_S8_UINT, 
			.DepthStencil = D3D12_DEPTH_STENCIL_VALUE({ .Depth = 1.0f, .Stencil = 0 })
		});

		for (auto i = 0; i < GetXrSwapchainImageCount(); ++i) {
			auto& DepthImage = DxDepthImages.emplace_back();
			CreateDepthResource(DepthImage.put(), Width, Height, ClearValue);
		}
	}

	virtual void CreateDxCommandList() override {
		CreateDxCommandListType(D3D12_COMMAND_LIST_TYPE_DIRECT, static_cast<const UINT>(GetXrSwapchainImageCount()));
	}
	
	virtual void CreateDxGeometry() override {
		// インダイレクトバッファ
		constexpr D3D12_DRAW_ARGUMENTS DA = {
			.VertexCountPerInstance = 1, 
			.InstanceCount = 2, // 左右分描画するので、インスタンス数は 2 とする
			.StartVertexLocation = 0, 
			.StartInstanceLocation = 0
		};
		auto& ID = DxIndirectBuffers.emplace_back();
		DX::CreateDxDefaultResource(ID.first.put(), static_cast<const UINT>(sizeof(DA)));
		constexpr std::array IADs = { D3D12_INDIRECT_ARGUMENT_DESC({ .Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW }), };
		const D3D12_COMMAND_SIGNATURE_DESC CSD = {
			.ByteStride = static_cast<const UINT>(sizeof(DA)),
			.NumArgumentDescs = static_cast<const UINT>(std::size(IADs)), .pArgumentDescs = std::data(IADs),
			.NodeMask = 0
		};
		auto& CS = ID.second;
		DX_VERIFY(DxDevice->CreateCommandSignature(&CSD, nullptr, __uuidof(CS), CS.put_void()));

		winrt::com_ptr<ID3D12Resource> UploadResIndirect;
		DX::CreateDxUploadResource(UploadResIndirect.put(), static_cast<const UINT>(sizeof(DA)), &DA);

		// コピーコマンドを発行
		{
			const auto CA = DxCommandAllocators[0].get();
			const auto CL = DxCommandLists[0].get();
			DX_VERIFY(CL->Reset(CA, nullptr)); {
				auto& ResIndirect = DxIndirectBuffers[0].first;
				CL->CopyBufferRegion(ResIndirect.get(), 0, UploadResIndirect.get(), 0, static_cast<const UINT64>(sizeof(DA)));

				const std::array RBs = {
					D3D12_RESOURCE_BARRIER({
						.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
						.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE,
						.Transition = D3D12_RESOURCE_TRANSITION_BARRIER({
							.pResource = ResIndirect.get(),
							.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
							.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST, .StateAfter = D3D12_RESOURCE_STATE_GENERIC_READ
						})
					}),
				};
				CL->ResourceBarrier(static_cast<UINT>(std::size(RBs)), std::data(RBs));
			} DX_VERIFY(CL->Close());
			SubmitDxCommand(0);
			WaitForDxFence(DxCommandQueues[0].get(), DxFence.get());
		}
	}

	virtual void CreateDxConstantBuffer() override {
		ConstantBuffers.resize(GetXrSwapchainImageCount());
		for (auto& i : ConstantBuffers) {
			// フレーム毎 b0 (ViewProj) ... 要 256 バイトアライメント
			const std::array ViewProjs = { DirectX::XMMatrixIdentity(), DirectX::XMMatrixIdentity() }; // 左右分 2 つ
			DX::CreateDxUploadResource(DxConstantBuffers.emplace_back().put(), static_cast<const UINT>(RoundUp256(sizeof(ViewProjs))), std::data(ViewProjs));
			i.ViewProj = DxConstantBuffers.back().get();

			// オブジェクト毎 b1 (World)
			const std::array World = { DirectX::XMMatrixIdentity() };
			DX::CreateDxUploadResource(DxConstantBuffers.emplace_back().put(), static_cast<const UINT>(RoundUp256(sizeof(World))), std::data(World));
			i.World = DxConstantBuffers.back().get();
		}
	}

	virtual void CreateDxViewport() override {
		constexpr FLOAT MinDepth = 0.0f, MaxDepth = 1.0f;
		uint32_t TotalWidth = 0;
		for (const auto& i : XrConfigurationViews) {
			const auto Width = i.recommendedImageRectWidth;
			const auto Height = i.recommendedImageRectHeight;
			DxViewports.emplace_back(D3D12_VIEWPORT({
				.TopLeftX = static_cast<const FLOAT>(TotalWidth), .TopLeftY = 0.0f,
				.Width = static_cast<const FLOAT>(Width), .Height = static_cast<const FLOAT>(Height),
				.MinDepth = MinDepth, .MaxDepth = MaxDepth
				}));
			DxScissorRects.emplace_back(D3D12_RECT({
				.left = static_cast<const LONG>(TotalWidth),
				.top = 0,
				.right = static_cast<const LONG>(TotalWidth + Width),
				.bottom = static_cast<LONG>(Height)
				}));
			TotalWidth += Width;
		}
	}

	virtual void CreateDxDescriptorHeap_RtvDsv() {
		// RTV デスクリプタヒープ
		const D3D12_DESCRIPTOR_HEAP_DESC RtvDesc = {
			.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
			.NumDescriptors = static_cast<const UINT>(GetXrSwapchainImageCount()),
			.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
			.NodeMask = 0
		};
		auto& RtvHeap = DxRtvHeaps.emplace_back();
		DX_VERIFY(DxDevice->CreateDescriptorHeap(&RtvDesc, __uuidof(RtvHeap), RtvHeap.put_void()));

		// DSV デスクリプタヒープ
		const D3D12_DESCRIPTOR_HEAP_DESC DsvDesc = {
			.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV,
			.NumDescriptors = static_cast<const UINT>(GetXrSwapchainImageCount()),
			.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
			.NodeMask = 0
		};
		auto& DsvHeap = DxDsvHeaps.emplace_back();
		DX_VERIFY(DxDevice->CreateDescriptorHeap(&DsvDesc, __uuidof(DsvHeap), DsvHeap.put_void()));
	}
	virtual void CreateDxDescriptorHeap_CbvSrvUav() {
		// デスクリプタヒープ
		const D3D12_DESCRIPTOR_HEAP_DESC Desc = {
			.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
			.NumDescriptors = static_cast<UINT>(std::size(DxConstantBuffers)),
			.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
			.NodeMask = 0
		};
		auto& Heap = DxCbvSrvUavHeaps.emplace_back();
		DX_VERIFY(DxDevice->CreateDescriptorHeap(&Desc, __uuidof(Heap), Heap.put_void()));

		auto Handle = Heap->GetCPUDescriptorHandleForHeapStart();
		const auto CbvIncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		for (const auto& i : DxConstantBuffers) {
			const D3D12_CONSTANT_BUFFER_VIEW_DESC CBVD = { .BufferLocation = i->GetGPUVirtualAddress(), .SizeInBytes = static_cast<const UINT>(i->GetDesc().Width), };
			DxDevice->CreateConstantBufferView(&CBVD, Handle);
			Handle.ptr += CbvIncSize;
		}
	}
	virtual void CreateDxDescriptorHeap() override {
		CreateDxDescriptorHeap_RtvDsv();
		CreateDxDescriptorHeap_CbvSrvUav();
	}

	virtual void CreateDxTargetView_RtvDsv() {
		// RTV ターゲットビュー
		const auto RrvDesc = D3D12_RENDER_TARGET_VIEW_DESC({
			.Format = static_cast<DXGI_FORMAT>(XrSwapchainFormat),
			.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D,
			.Texture2D = D3D12_TEX2D_RTV({ .MipSlice = 0, .PlaneSlice = 0 })
			});
		auto& RtvHeap = DxRtvHeaps[0];
		auto RtvHandle = RtvHeap->GetCPUDescriptorHandleForHeapStart();
		const auto RtvIncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
		for (auto& i : XrImages[0]) {
			DxDevice->CreateRenderTargetView(i.texture, &RrvDesc, RtvHandle);
			RtvHandle.ptr += RtvIncSize;
		}

		// DSV ターゲットビュー
		const auto DsvDesc = D3D12_DEPTH_STENCIL_VIEW_DESC({
				.Format = DepthFormat,
				.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D,
				.Flags = D3D12_DSV_FLAG_NONE,
				.Texture2D = D3D12_TEX2D_DSV({ .MipSlice = 0 })
			});
		auto& DsvHeap = DxDsvHeaps[0];
		auto DsvHandle = DsvHeap->GetCPUDescriptorHandleForHeapStart();
		const auto DsvIncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
		if (!std::empty(XrDepthSwapchains)) {
			for (auto& i : XrDepthImages[0]) {
				DxDevice->CreateDepthStencilView(i.texture, &DsvDesc, DsvHandle);
				DsvHandle.ptr += DsvIncSize;
			}
		}
		else {
			for(auto& i : DxDepthImages) {
				DxDevice->CreateDepthStencilView(i.get(), &DsvDesc, DsvHandle);
				DsvHandle.ptr += DsvIncSize;
			}
		}
	}
	virtual void CreateDxTargetView() override {
		CreateDxTargetView_RtvDsv();
	}
	
	virtual void PopulateDxCommandList(const size_t i) override	{
		const auto CA = DxCommandAllocators[0].get();
		const auto CL = DxCommandLists[i].get();
		DX_VERIFY(CL->Reset(CA, nullptr)); {
			// ビューポート、シザー
			CL->RSSetViewports(static_cast<UINT>(std::size(DxViewports)), std::data(DxViewports));
			CL->RSSetScissorRects(static_cast<UINT>(std::size(DxScissorRects)), std::data(DxScissorRects));

			// RTV ハンドル
			auto& RtvHeap = DxRtvHeaps[0];
			auto RtvHandle = RtvHeap->GetCPUDescriptorHandleForHeapStart();
			const auto RtvIncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
			RtvHandle.ptr += RtvIncSize * i;

			// DSV ハンドル
			auto& DsvHeap = DxDsvHeaps[0];
			auto DsvHandle = DsvHeap->GetCPUDescriptorHandleForHeapStart();

			// レンダーターゲット
			const std::array RTCHs = { RtvHandle };
			CL->OMSetRenderTargets(static_cast<UINT>(std::size(RTCHs)), std::data(RTCHs), FALSE, &DsvHandle);

			// 描画コマンド発行
			{
				CL->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_1_CONTROL_POINT_PATCHLIST);
				CL->ExecuteIndirect(DxIndirectBuffers[0].second.get(), 1, DxIndirectBuffers[0].first.get(), 0, nullptr, 0);
			}
		} DX_VERIFY(CL->Close());
	}

	virtual void Init() {
		CreateXrInstance();

		CreateDxDevice();
		CreateDxCommandQueue();
		
		CreateDxFence();

#if defined(XR_USE_GRAPHICS_API_D3D12)
		CreateXrSession(DX::DxDevice.get(), DX::DxCommandQueues[0].get());
#endif
		EnumerateSrdDevice();
		EnumerateSrdPanelSpecs();

		CreateXrReferenceSpace();
		CreateXrViews();

		CreateXrSwapchain(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);
		GetXrSwapchainImage();

		CreateDxCommandList();

		CreateDxGeometry();

		CreateDxConstantBuffer();
		CreateDxTexture();
		CreateDxUnorderedAccessBuffer();

		CreateDxRootSignature();

		CreateDxPipelineState();

		CreateDxDescriptorHeap();

		CreateDxTargetView();

		CreateDxViewport();

		for (auto i = 0; i < GetXrSwapchainImageCount(); ++i) {
			PopulateDxCommandList(i);
		}

		BeginXrSession();
	}

	virtual void SubmitDrawCommandXr(const uint32_t Index) override {
		// PerFrame CBV b0 (ViewProjection)
		{
			auto ViewProj = ConstantBuffers[Index].ViewProj;

			BYTE* Mapped;
			DX_VERIFY(ViewProj->Map(0, nullptr, reinterpret_cast<void**>(&Mapped))); {
				auto Mat = reinterpret_cast<DirectX::XMMATRIX*>(Mapped);

				//Mat[0] = GetViewProjectionMatrix(XrViews[0]);
				//Mat[1] = GetViewProjectionMatrix(XrViews[1]);

				// 位置調整
				const auto Trans = DirectX::XMMatrixTranslation(0.0f, 0.0f, -1.0f);
				Mat[0] = DirectX::XMMatrixMultiply(Trans, GetViewProjectionMatrix(XrViews[0]));
				Mat[1] = DirectX::XMMatrixMultiply(Trans, GetViewProjectionMatrix(XrViews[1]));

#ifdef  _DEBUG
				// デバイスが見つからない場合は無難な View, Proj にしておく (末尾に Deviceless が入る為、見つかった場合には 2 以上になるはず)
				if (std::size(SrdDeviceInfos) < 2) {
					const auto View = DirectX::XMMatrixLookAtRH(DirectX::XMVectorSet(0, 0, 1, 0), DirectX::XMVectorZero(), DirectX::XMVectorSet(0, 1, 0, 0));
					const auto Proj = DirectX::XMMatrixPerspectiveFovRH(DirectX::XMConvertToRadians(90.0f), 1.0f, 0.1f, 100.0f);
					Mat[0] = DirectX::XMMatrixMultiply(View, Proj);
					Mat[1] = DirectX::XMMatrixMultiply(View, Proj);
				}
#endif
			} ViewProj->Unmap(0, nullptr);
		}

		// PerObject CBV b1 (World)
		{
			auto World = ConstantBuffers[Index].World;

			BYTE* Mapped;
			DX_VERIFY(World->Map(0, nullptr, reinterpret_cast<void**>(&Mapped))); {
				auto Mat = reinterpret_cast<DirectX::XMMATRIX*>(Mapped);
				Mat[0] = DirectX::XMMatrixIdentity();
			} World->Unmap(0, nullptr);
		}
		SubmitDxCommand(Index);
	}
	virtual void WaitDrawCommandXr() override {
		// CPU でやることがあればここでやる

		WaitForDxFence(DxCommandQueues[0].get(), DxFence.get());
	}

	virtual void Update() {
		PollXrEvent();

		// SRD 連携 #TODO
		//constexpr auto ViewSpaceScale = 15.0f;
		//const auto ScalingMode = !std::empty(SRD::SrdPanelSpecs) && false;
		//const auto ScaleFactor = ScalingMode ? SrdPanelSpecs[static_cast<std::size_t>(SrdPanelIndex)].width / SrdPanelSpecs[0].width : 1.0f;
		//sony::openxr::extension::SetViewSpaceScale(XrSession, ViewSpaceScale / ScaleFactor);

		UpdateXr();
	}

	virtual void Destroy() {
		EndXrSession();
		DestroyXr();
		DestroyDx();
	}
	virtual void ReCreate() {
		Destroy();
		Init();
	}

	static DirectX::XMMATRIX GetViewMatrix(const XrView& View) {
		const auto Trs = DirectX::XMMatrixTranslationFromVector(DirectX::XMLoadFloat3(reinterpret_cast<const DirectX::XMFLOAT3*>(&View.pose.position)));
		const auto Rot = DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(reinterpret_cast<const DirectX::XMFLOAT4*>(&View.pose.orientation)));
		return DirectX::XMMatrixInverse(nullptr, DirectX::XMMatrixMultiply(Rot, Trs));
	}
	static DirectX::XMMATRIX GetProjectionMatrix(const XrView& View, const float NearZ = 0.01f, const float FarZ = 100.0f) {
		const auto Left = std::tan(View.fov.angleLeft) * NearZ;
		const auto Right = std::tan(View.fov.angleRight) * NearZ;
		const auto Bottom = std::tan(View.fov.angleDown) * NearZ;
		const auto Top = std::tan(View.fov.angleUp) * NearZ;

		return DirectX::XMMatrixPerspectiveOffCenterRH(Left, Right, Bottom, Top, NearZ, FarZ);
	}
	static DirectX::XMMATRIX GetViewProjectionMatrix(const XrView& View, const float NearZ = 0.01f, const float FarZ = 100.0f) {
		return DirectX::XMMatrixMultiply(GetViewMatrix(View), GetProjectionMatrix(View, NearZ, FarZ));
	}
};