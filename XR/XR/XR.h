#pragma once

#include "Resource.h"

#if defined(XR_USE_GRAPHICS_API_D3D12)
#include "..\DX.h"
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
#include "..\VK.h"
#endif
#include "..\OpenXR.h"
#include "..\SRD.h"

class XR : public OpenXR
#ifdef USE_SRD
	, public SRD
#endif
#if defined(XR_USE_GRAPHICS_API_D3D12)
	, public DX
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
	, public VK
#endif
{
public:
	XR() : OpenXR()
#ifdef USE_SRD
		, SRD()
#endif
#if defined(XR_USE_GRAPHICS_API_D3D12)
		, DX()
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
		, VK()
#endif
	{}

	virtual void Init() {
		OpenXR::CreateXrInstance();

		DX::CreateDxDevice();
		DX::CreateDxCommandQueue();

#if defined(XR_USE_GRAPHICS_API_D3D12)
		OpenXR::CreateSession(DX::DxDevice.get(), DX::DxCommandQueue.get());
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
		OpenXR::CreateSession(VkInstance Instance, VkPhysicalDevice PhysicalDevice, VkDevice Device, uint32_t QueueFamilyIndex, uint32_t QueueIndex);
#endif
		SRD::EnumerateSrdDevice();

		OpenXR::CreateXrReferenceSpace();
		OpenXR::CreateXrViews();

		OpenXR::CreateXrSwapchain(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_D32_FLOAT);
		OpenXR::GetXrSwapchainImage();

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
			for (auto i = 0; i < std::size(XrSwapchains);++i) {
				const auto& Swapchain = XrSwapchains[i];

				// 利用可能な画像のインデックスを取得
				constexpr XrSwapchainImageAcquireInfo SIAI = {
					.type = XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO,
					.next = XR_NULL_HANDLE,
				};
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
						//const auto ProjectionL = Projection(FovY, Aspect, NearZ, FarZ);

						const auto& Ori = Left.pose.orientation;
						//const auto R = RotQuaternion(Ori);
						const auto& Pos = Left.pose.position;
						//const auto T = Trans(Pos);
						//const auto ViewL = Inv(T * R);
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
						//const auto ProjectionR = Projection(FovY, Aspect, NearZ, FarZ);

						const auto& Ori = Right.pose.orientation;
						//const auto R = RotQuaternion(Ori);
						const auto& Pos = Right.pose.position;
						//const auto T = Trans(Pos);
						//const auto ViewR = Inv(T * R);
					}
				}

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