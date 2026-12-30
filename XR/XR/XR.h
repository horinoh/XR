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
		CreateXrInstance();

#if defined(XR_USE_GRAPHICS_API_D3D12)
		CreateDxDevice();
		CreateDxCommandQueue();
		CreateXrSession(DxDevice.get(), DxCommandQueues[0].get());
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
		OpenXR::CreateSession(VkInstance Instance, VkPhysicalDevice PhysicalDevice, VkDevice Device, uint32_t QueueFamilyIndex, uint32_t QueueIndex);
#endif
		EnumerateSrdDevice();
		EnumerateSrdPanelSpecs();

		CreateXrReferenceSpace();
		CreateXrViews();

		CreateXrSwapchain(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_D32_FLOAT);
		GetXrSwapchainImage();

		BeginXrSession();
	}

	virtual void Update() {
		PollXrEvent();

		// SRD 連携 #TODO
		//constexpr auto ViewSpaceScale = 15.0f;
		//const auto ScalingMode = !std::empty(SRD::SrdPanelSpecs) && false;
		//const auto ScaleFactor = ScalingMode ? SRD::SrdPanelSpecs[static_cast<std::size_t>(SRD::SrdPanelIndex)].width / SRD::SrdPanelSpecs[0].width : 1.0f;
		//sony::openxr::extension::SetViewSpaceScale(XrSession, ViewSpaceScale / ScaleFactor);

		UpdateXr();
	}

	virtual void Destroy() {
		EndXrSession();

		DestroyXr();
	}
};