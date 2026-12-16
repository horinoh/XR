#pragma once

#include "Win.h"

#include <vector>
#include <format>

#if defined(XR_USE_GRAPHICS_API_D3D12)
#include <d3d12.h>
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
#include <vulkan/vulkan.h>
#endif

#if __has_include(<openxr/openxr.h>)
#include <openxr/openxr.h>
#include <openxr/openxr_platform_defines.h>
#include <openxr/openxr_platform.h>
#include <openxr/openxr_reflection.h>
//#include <openxr/xr_linear.h>
#endif

#ifdef _DEBUG
#define XR_VERIFY(_X) { const auto Res = (_X); if(!XR_SUCCEEDED(Res)) { char Buf[XR_MAX_RESULT_STRING_SIZE]; xrResultToString(XrInstance, Res, Buf); LOGA(std::data(std::format(" [ {} ] ", Buf))); __debugbreak(); } }
#else
#define XR_VERIFY(_X) (_X)
#endif

class OpenXR
{
public:	
	static const char* GetXrViewConfigurationTypeName(XrViewConfigurationType Type) {
		switch (Type) {
#define MAKE_CASE(Name, Val) case Name: return #Name;
			XR_LIST_ENUM_XrViewConfigurationType(MAKE_CASE)
#undef MAKE_CASE
		default: return "UNKNOWN";
		}
	}

	virtual void CreateXrInstance();

#if defined(XR_USE_GRAPHICS_API_D3D12)
	virtual void CreateSession(ID3D12Device *Device, ID3D12CommandQueue *Queue);
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
	virtual void CreateSession(VkInstance Instance, VkPhysicalDevice PhysicalDevice, VkDevice Device, uint32_t QueueFamilyIndex, uint32_t QueueIndex);
#endif

	virtual void CreateXrReferenceSpace();

	virtual void CreateXrViews();

	virtual void CreateXrSwapchain(const int64_t PreferredFormat, const int64_t PreferredDepthFormat);
#if defined(XR_USE_GRAPHICS_API_D3D12)
	virtual void CreateXrSwapchain(const DXGI_FORMAT PreferredFormat, const DXGI_FORMAT PreferredDepthFormat) {
		CreateXrSwapchain(static_cast<int64_t>(PreferredFormat), static_cast<int64_t>(PreferredDepthFormat));
	}
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
	virtual void CreateXrSwapchain(const VkFormat PreferredFormat, const VkFormat PreferredDepthFormat) {
		CreateXrSwapchain(static_cast<int64_t>(PreferredFormat), static_cast<int64_t>(PreferredDepthFormat));
	}
#endif
	virtual void GetXrSwapchainImage();

	virtual void BeginXrSession();
	virtual void EndXrSession();

	virtual void PollXREvent();
	virtual void BeginXrFrame();
	virtual void EndXrFrame();

	virtual void DrawXr(const uint32_t Index) {}
	virtual void UpdateXr();

	virtual void DestroyXr();

	bool HasDepth() const { return XrDepthSwapchainFormat != -1; }

protected:
	XrInstance XrInstance = XR_NULL_HANDLE;
	XrSystemId XrSystemId;

	XrSession XrSession = XR_NULL_HANDLE;

	XrSpace XrReferenceSpace = XR_NULL_HANDLE;

	XrViewConfigurationType XrViewConfigType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
	std::vector<XrViewConfigurationView> XrConfigurationViews;
	std::vector<XrView> XrViews;

	std::vector<XrCompositionLayerProjectionView> XrProjectionViews;
	std::vector<XrCompositionLayerDepthInfoKHR> XrDepthInfos;

	std::vector<XrSwapchain> XrSwapchains;
	int64_t XrSwapchainFormat = -1;
	std::vector<XrSwapchain> XrDepthSwapchains;
	int64_t XrDepthSwapchainFormat = -1;
#if defined(XR_USE_GRAPHICS_API_D3D12)
	std::vector<std::vector<XrSwapchainImageD3D12KHR>> XrImages;
	std::vector<std::vector<XrSwapchainImageD3D12KHR>> XrDepthImages;
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
	std::vector<std::vector<XrSwapchainImageVulkanKHR>> XrImages;
	std::vector<std::vector<XrSwapchainImageVulkanKHR>> XrDepthImages;
#endif

	XrFrameState XrFrameState = {
		.type = XR_TYPE_FRAME_STATE,
		.next = XR_NULL_HANDLE,
	};
};