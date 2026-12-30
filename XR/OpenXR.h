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

#define MAKE_CASE(Name, Val) case Name: return #Name;
#define MAKE_TO_STRING(EnumType) inline const char* ToString(EnumType Type) {\
	switch (Type) {\
		XR_LIST_ENUM_ ## EnumType(MAKE_CASE)\
		default: return "Unknown" #EnumType;\
	}\
}
MAKE_TO_STRING(XrViewConfigurationType)
MAKE_TO_STRING(XrSessionState)

class OpenXR
{
public:	
	OpenXR() 
#ifdef PERFORMANCE_COUNTER
		: PerfCounter("[PerformanceCounter]")
#endif
	{}
	virtual void CreateXrInstance();

#if defined(XR_USE_GRAPHICS_API_D3D12)
	virtual void CreateXrSession(ID3D12Device *Device, ID3D12CommandQueue *Queue);
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
	virtual void CreateSession(VkInstance Instance, VkPhysicalDevice PhysicalDevice, VkDevice Device, uint32_t QueueFamilyIndex, uint32_t QueueIndex);
#endif

	virtual void CreateXrReferenceSpace();

	virtual void CreateXrViews();

	virtual void CreateXrSwapchain(const int64_t PreferredFormat);
#if defined(XR_USE_GRAPHICS_API_D3D12)
	virtual void CreateXrSwapchain(const DXGI_FORMAT PreferredFormat) {
		CreateXrSwapchain(static_cast<int64_t>(PreferredFormat));
	}
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
	virtual void CreateXrSwapchain(const VkFormat PreferredFormat) {
		CreateXrSwapchain(static_cast<int64_t>(PreferredFormat));
	}
#endif
	// スワップチェインの深度フォーマットが取れない場合に自前で作成する用
	virtual void CreateXrDepthImages() {}

	virtual void GetXrSwapchainImage();
	size_t GetXrSwapchainImageCount(const size_t i = 0) const { return std::size(XrImages[i]); }

	virtual void BeginXrSession();
	virtual void EndXrSession();

	virtual void PollXrEvent();
	virtual void WaitXrSessionState(XrSessionState State) {
		XrEventDataBuffer EDB = { .type = XR_TYPE_EVENT_DATA_BUFFER, .next = XR_NULL_HANDLE };
		while (true) {
			while (XR_SUCCESS == xrPollEvent(XrInstance, &EDB)) {
				char Buf[XR_MAX_STRUCTURE_NAME_SIZE];
				xrStructureTypeToString(XrInstance, EDB.type, Buf);
				LOGA(std::data(std::format("[xrPollEvent] {}\n", Buf)));
				switch (EDB.type) {
				case XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED:
					if (State == reinterpret_cast<XrEventDataSessionStateChanged*>(&EDB)->state) {
						return;
					}
					break;
				}
			}
		}
	}

	virtual void BeginXrFrame();
	virtual void EndXrFrame();

	// スワップチェインイメージの利用可能待ち
	virtual void WaitSwapchainXr(const uint32_t Index);
	// 描画コマンドの発行
	virtual void SubmitDrawCommandXr(const uint32_t Index) {}
	// 描画コマンドの完了待ち
	virtual void WaitDrawCommandXr() {}

	virtual bool IsXrSessionRunning() {
		switch (XrSessionState) {
		//case XR_SESSION_STATE_READY:
		case XR_SESSION_STATE_SYNCHRONIZED:
		case XR_SESSION_STATE_VISIBLE:
		case XR_SESSION_STATE_FOCUSED:
			return true;
		}
		return false;
	}
	virtual void UpdateXr();

	virtual void DestroyXr();

protected:
	XrInstance XrInstance = XR_NULL_HANDLE;
	XrSystemId XrSystemId;

	XrSession XrSession = XR_NULL_HANDLE;
	XrSessionState XrSessionState = XR_SESSION_STATE_UNKNOWN;

	XrSpace XrReferenceSpace = XR_NULL_HANDLE;

	XrViewConfigurationType XrViewConfigType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
	std::vector<XrViewConfigurationView> XrConfigurationViews;
	std::vector<XrView> XrViews;

	std::vector<XrCompositionLayerProjectionView> XrProjectionViews;
	std::vector<XrCompositionLayerDepthInfoKHR> XrDepthInfos;

	std::vector<XrSwapchain> XrSwapchains;
	int64_t XrSwapchainFormat = -1;
	std::vector<XrSwapchain> XrDepthSwapchains;
	//int64_t XrDepthSwapchainFormat = -1;
#if defined(XR_USE_GRAPHICS_API_D3D12)
	DXGI_FORMAT DepthFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
	std::vector<std::vector<XrSwapchainImageD3D12KHR>> XrImages;
	std::vector<std::vector<XrSwapchainImageD3D12KHR>> XrDepthImages;
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
	VkFormat DepthFormat = VK_FORMAT_D24_UNORM_S8_UINT;
	std::vector<std::vector<XrSwapchainImageVulkanKHR>> XrImages;
	std::vector<std::vector<XrSwapchainImageVulkanKHR>> XrDepthImages;
#endif
	uint32_t XrSwapchainImageIndex = 0;

	XrFrameState XrFrameState = {
		.type = XR_TYPE_FRAME_STATE,
		.next = XR_NULL_HANDLE,
	};

#ifdef PERFORMANCE_COUNTER
	PerformanceCounter PerfCounter;
#endif
};