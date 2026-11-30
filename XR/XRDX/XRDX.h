#pragma once

#include "Resource.h"

#if defined(XR_USE_GRAPHICS_API_D3D12)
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

	virtual void CreateDxDescriptorHeap() override
	{
		// RTV デスクリプタヒープ
		constexpr D3D12_DESCRIPTOR_HEAP_DESC RtvDesc = {
			.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
			.NumDescriptors = 3,
			.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
			.NodeMask = 0
		};
		auto& RtvHeap = RtvHeaps.emplace_back();
		DX_VERIFY(DxDevice->CreateDescriptorHeap(&RtvDesc, __uuidof(RtvHeap), RtvHeap.put_void()));

		// DSV デスクリプタヒープ
		constexpr D3D12_DESCRIPTOR_HEAP_DESC DsvDesc = {
			.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV,
			.NumDescriptors = 1,
			.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
			.NodeMask = 0
		};
		auto& DsvHeap = DsvHeaps.emplace_back();
		DX_VERIFY(DxDevice->CreateDescriptorHeap(&DsvDesc, __uuidof(DsvHeap), DsvHeap.put_void()));
	}

	virtual void CreateDxTargetView() override {
		// RTV ターゲットビュー
		const auto& Image = XrImages[0];
		const auto RrvDesc = D3D12_RENDER_TARGET_VIEW_DESC({
			.Format = static_cast<DXGI_FORMAT>(XrSwapchainFormat),
			.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D,
			.Texture2D = D3D12_TEX2D_RTV({ .MipSlice = 0, .PlaneSlice = 0 })
			});
		auto& RtvHeap = RtvHeaps[0];
		auto RtvHandle = RtvHeap->GetCPUDescriptorHandleForHeapStart();
		const auto RtvIncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
		for (auto i = 0; i < std::size(Image); ++i) {
			RtvHandle.ptr += RtvIncSize * i;
			DxDevice->CreateRenderTargetView(Image[i].texture, &RrvDesc, RtvHandle);
		}

		// DSV ターゲットビュー
		if (XrDepthSwapchainFormat != -1) {
			const auto& DepthImage = XrDepthImages[0];
			const auto DsvDesc = D3D12_DEPTH_STENCIL_VIEW_DESC({
				.Format = static_cast<DXGI_FORMAT>(XrDepthSwapchainFormat),
				.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D,
				.Flags = D3D12_DSV_FLAG_NONE,
				.Texture2D = D3D12_TEX2D_DSV({ .MipSlice = 0 })
				});
			auto& DsvHeap = DsvHeaps[0];
			auto DsvHandle = DsvHeap->GetCPUDescriptorHandleForHeapStart();
			DxDevice->CreateDepthStencilView(DepthImage[0].texture, &DsvDesc, DsvHandle);
		}
	}

	virtual void PopulateDxCommandList(const size_t i) override	{
		const auto CA = DxCommandAllocators[0].get();
		const auto CL = DxCommandLists[i].get();
		DX_VERIFY(CL->Reset(CA, nullptr)); {
			// ビューポート、シザー
			CL->RSSetViewports(static_cast<UINT>(std::size(DxViewports)), std::data(DxViewports));
			CL->RSSetScissorRects(static_cast<UINT>(std::size(DxScissorRects)), std::data(DxScissorRects));
	
			//CL->SetGraphicsRootSignature(RootSignatures[0].get());

			// RTV ハンドル
			auto& RtvHeap = RtvHeaps[0];
			auto RtvHandle = RtvHeap->GetCPUDescriptorHandleForHeapStart();
			const auto RtvIncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
			RtvHandle.ptr += RtvIncSize * i;

			if (XrDepthSwapchainFormat != -1) {
				// レンダーターゲット
				const std::array RTCHs = { RtvHandle };
				CL->OMSetRenderTargets(static_cast<UINT>(std::size(RTCHs)), std::data(RTCHs), FALSE, nullptr);

				// クリア
				constexpr std::array<D3D12_RECT, 0> Rects = {};
				CL->ClearRenderTargetView(RtvHandle, DirectX::Colors::SkyBlue, static_cast<UINT>(std::size(Rects)), std::data(Rects));
			} else {
				// DSV ハンドル
				auto& DsvHeap = DsvHeaps[0];
				auto DsvHandle = DsvHeap->GetCPUDescriptorHandleForHeapStart();

				// レンダーターゲット
				const std::array RTCHs = { RtvHandle };
				CL->OMSetRenderTargets(static_cast<UINT>(std::size(RTCHs)), std::data(RTCHs), FALSE, &DsvHandle);

				// クリア
				constexpr std::array<D3D12_RECT, 0> Rects = {};
				CL->ClearRenderTargetView(RtvHandle, DirectX::Colors::SkyBlue, static_cast<UINT>(std::size(Rects)), std::data(Rects));
				CL->ClearDepthStencilView(DsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, static_cast<UINT>(std::size(Rects)), std::data(Rects));
			}
		} DX_VERIFY(CL->Close());
	}

	virtual void Init() {
		OpenXR::CreateXrInstance();

		DX::CreateDxDevice();
		DX::CreateDxCommandQueue();
		
		DX::CreateDxFence();

#if defined(XR_USE_GRAPHICS_API_D3D12)
		OpenXR::CreateSession(DX::DxDevice.get(), DX::DxCommandQueue.get());
#endif
		SRD::EnumerateSrdDevice();

		OpenXR::CreateXrReferenceSpace();
		OpenXR::CreateXrViews();

		// Xrスワップチェイン作成の後だとダメ
		DX::CreateDxCommandList(3/*static_cast<const UINT>(std::size(XrImages[0]))*/);

		CreateDxDescriptorHeap();

		OpenXR::CreateXrSwapchain(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_D32_FLOAT);
		OpenXR::GetXrSwapchainImage();

		CreateDxTargetView();

		const auto& CV = XrConfigurationViews[0];
		DX::CreateDxViewport(static_cast<const FLOAT>(CV.maxImageRectWidth), static_cast<const FLOAT>(CV.recommendedImageRectHeight));

		for (auto i = 0; i < std::size(DxCommandLists); ++i) {
			PopulateDxCommandList(i);
		}

		OpenXR::BeginXrSession();
	}

	virtual void Update() {
		constexpr auto ViewSpaceScale = 15.0f;
		const auto ScalingMode = !std::empty(SRD::SrdPanelSpecs) && true;
		const auto ScaleFactor = ScalingMode ? SRD::SrdPanelSpecs[static_cast<std::size_t>(SRD::SrdPanelIndex)].width / SRD::SrdPanelSpecs[0].width : 1.0f;
		sony::openxr::extension::SetViewSpaceScale(XrSession, ViewSpaceScale / ScaleFactor);

		OpenXR::BeginXrFrame();
		{
			const auto HasDepth = !std::empty(XrDepthSwapchains);
			for (auto i = 0; i < std::size(XrSwapchains); ++i) {
				const auto& Swapchain = XrSwapchains[i];

				// 利用可能な画像のインデックスを取得
				constexpr XrSwapchainImageAcquireInfo SIAI = {
					.type = XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO,
					.next = XR_NULL_HANDLE,
				};
				uint32_t Index;
				XR_VERIFY(xrAcquireSwapchainImage(Swapchain, &SIAI, &Index));

				// 画像が利用可能になるのを待つ
				constexpr XrSwapchainImageWaitInfo SIWI = {
					.type = XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO,
					.next = XR_NULL_HANDLE,
					.timeout = 1000,
				};
				XR_VERIFY(xrWaitSwapchainImage(Swapchain, &SIWI));
				if (HasDepth) {
					XR_VERIFY(xrWaitSwapchainImage(XrDepthSwapchains[i], &SIWI));
				}
				{
					XrProjectionViews[i].fov = XrViews[i].fov;
					XrProjectionViews[i].pose = XrViews[i].pose;

					// 左右のプロジェクション、ビューマトリクスを求める
					constexpr auto NearZ = 0.01f;
					constexpr auto FarZ = 100.0f;
					const auto& Left = XrViews[0];
					{
						const auto TanL = std::tanf(Left.fov.angleLeft);
						const auto TanR = std::tanf(Left.fov.angleRight);
						const auto TanD = std::tanf(Left.fov.angleDown);
						const auto TanU = std::tanf(Left.fov.angleUp);
						const auto FovX = TanR - TanL;
						const auto FovY = TanU - TanD;

						const auto Aspect = FovX / FovY;
						const auto ProjectionL = DirectX::XMMatrixPerspectiveFovLH(FovY, Aspect, NearZ, FarZ);

						const auto& Ori = Left.pose.orientation;
						const auto Quat = DirectX::XMFLOAT4(Ori.x, Ori.y, Ori.z, Ori.w);
						const auto R = DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&Quat));
						const auto& Pos = Left.pose.position;
						const auto T = DirectX::XMMatrixTranslation(Pos.x, Pos.y, Pos.z);
						const auto ViewL = DirectX::XMMatrixInverse(nullptr, DirectX::XMMatrixMultiply(T, R));
					}
					const auto& Right = XrViews[1];
					{
						const auto TanL = std::tanf(Right.fov.angleLeft);
						const auto TanR = std::tanf(Right.fov.angleRight);
						const auto TanD = std::tanf(Right.fov.angleDown);
						const auto TanU = std::tanf(Right.fov.angleUp);
						const auto FovX = TanR - TanL;
						const auto FovY = TanU - TanD;

						const auto Aspect = FovX / FovY;
						const auto ProjectionR = DirectX::XMMatrixPerspectiveFovLH(FovY, Aspect, NearZ, FarZ);

						const auto& Ori = Right.pose.orientation;
						const auto Quat = DirectX::XMFLOAT4(Ori.x, Ori.y, Ori.z, Ori.w);
						const auto R = DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&Quat));
						const auto& Pos = Right.pose.position;
						const auto T = DirectX::XMMatrixTranslation(Pos.x, Pos.y, Pos.z);
						const auto ViewR = DirectX::XMMatrixInverse(nullptr, DirectX::XMMatrixMultiply(T, R));
					}
				}

				DX::WaitForDxFence(DxCommandQueue.get(), DxFence.get());

				DX::SubmitDxCommand(Index);

				// 描画完了した画像を返却
				constexpr XrSwapchainImageReleaseInfo SIRI = {
					.type = XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO,
					.next = XR_NULL_HANDLE,
				};
				XR_VERIFY(xrReleaseSwapchainImage(Swapchain, &SIRI));
				if (HasDepth) {
					XR_VERIFY(xrReleaseSwapchainImage(XrDepthSwapchains[i], &SIRI));
				}
			}
		}
		OpenXR::EndXrFrame();
	}

	virtual void Destroy() {
		OpenXR::EndXrSession();

		OpenXR::DestroyXr();
	}
};