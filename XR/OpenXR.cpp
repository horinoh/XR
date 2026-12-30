#include <array>
#include <vector>
#include <iostream>
#include <cassert>
#include <algorithm>

#include "OpenXR.h"

void OpenXR::CreateXrInstance()
{
	// エクステンションを列挙 (SRD は Vulkan には非対応っぽい...)
	uint32_t ExtCount = 0;
	XR_VERIFY(xrEnumerateInstanceExtensionProperties(nullptr, ExtCount, &ExtCount, nullptr));
	std::vector<XrExtensionProperties> Extensions(ExtCount, XrExtensionProperties({ .type = XR_TYPE_EXTENSION_PROPERTIES, .next = nullptr }));
	XR_VERIFY(xrEnumerateInstanceExtensionProperties(nullptr, ExtCount, &ExtCount, std::data(Extensions)));
	LOGA("[xrEnumerateInstanceExtensionProperties]\n");
	for (const auto& i : Extensions) {
		LOGA(std::data(std::format("\t{}\n", i.extensionName)));
	}

	// 使用するレイヤー
	const std::array<const char*, 0> LayerNames = {};
	LOGA("[.enabledApiLayerNames]\n");
	for (auto i : LayerNames) {
		LOGA(std::data(std::format("\t{}\n", i)));
	}
	// 使用するエクステンション
	std::vector<const char*> ExtensionNames;
	for (const auto& i : Extensions) {
#if defined(XR_USE_GRAPHICS_API_D3D12)
		if (i.extensionName == std::string(XR_KHR_D3D12_ENABLE_EXTENSION_NAME)) {
			ExtensionNames.emplace_back(i.extensionName);
		}
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
		if (i.extensionName == std::string(XR_KHR_VULKAN_ENABLE_EXTENSION_NAME)) {
			ExtensionNames.emplace_back(i.extensionName);
		}
#endif
#ifdef _DEBUG
		if (i.extensionName == std::string(XR_EXT_DEBUG_UTILS_EXTENSION_NAME)) {
			ExtensionNames.emplace_back(i.extensionName);
		}
#endif
	}
	LOGA("[.enabledExtensionNames]\n");
	for (auto i : ExtensionNames) {
		LOGA(std::data(std::format("\t{}\n", i)));
	}

	// インスタンスの作成
	const XrInstanceCreateInfo ICI = {
		.type = XR_TYPE_INSTANCE_CREATE_INFO,
		.next = XR_NULL_HANDLE,
		.createFlags = 0,
		.applicationInfo = {
			.applicationName = "OpenXR", .applicationVersion = 1,
			.engineName = "Visual Studio", .engineVersion = 2026,
			//.apiVersion = XR_CURRENT_API_VERSION,
			.apiVersion = XR_API_VERSION_1_0,
		},
		.enabledApiLayerCount = static_cast<uint32_t>(std::size(LayerNames)), .enabledApiLayerNames = std::data(LayerNames),
		.enabledExtensionCount = static_cast<uint32_t>(std::size(ExtensionNames)), .enabledExtensionNames = std::data(ExtensionNames),
	};
	XR_VERIFY(xrCreateInstance(&ICI, &XrInstance));
	LOGA("[xrCreateInstance]\n");

	// システムIDの取得
	constexpr XrSystemGetInfo SGI = {
		.type = XR_TYPE_SYSTEM_GET_INFO,
		.next = XR_NULL_HANDLE,
		.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY,
	};
	XR_VERIFY(xrGetSystem(XrInstance, &SGI, &XrSystemId));
	LOGA("[xrGetSystem]\n");
	LOGA(std::data(std::format("\tSystemId = {}\n", XrSystemId)));
}

#if defined(XR_USE_GRAPHICS_API_D3D12)
void OpenXR::CreateXrSession(ID3D12Device* DxDevice, ID3D12CommandQueue* DxQueue)
{
	//!< グラフィックス要件をチェック (セッション開始前に必要)
	XrGraphicsRequirementsD3D12KHR GR = {
		.type = XR_TYPE_GRAPHICS_REQUIREMENTS_D3D12_KHR,
		.next = XR_NULL_HANDLE,
		.adapterLuid = { 0 },
		.minFeatureLevel = D3D_FEATURE_LEVEL_12_0,
	};
	PFN_xrGetD3D12GraphicsRequirementsKHR GetGraphicsRequirements = nullptr;
	XR_VERIFY(xrGetInstanceProcAddr(XrInstance, "xrGetD3D12GraphicsRequirementsKHR", reinterpret_cast<PFN_xrVoidFunction*>(&GetGraphicsRequirements)));
	XR_VERIFY(GetGraphicsRequirements(XrInstance, XrSystemId, &GR));
	LOGA("[GetGraphicsRequirements]\n");
	LOGA(std::data(std::format("\t.adapterLuid = {}.{}\n", GR.adapterLuid.HighPart, GR.adapterLuid.LowPart)));
	LOGA("\t.minFeatureLevel = ");
	switch (GR.minFeatureLevel) {
	case D3D_FEATURE_LEVEL_12_0: LOGA(std::data(std::format("{}\n", "D3D_FEATURE_LEVEL_12_0"))); break;
	case D3D_FEATURE_LEVEL_12_1: LOGA(std::data(std::format("{}\n", "D3D_FEATURE_LEVEL_12_1"))); break;
	case D3D_FEATURE_LEVEL_12_2: LOGA(std::data(std::format("{}\n", "D3D_FEATURE_LEVEL_12_2"))); break;
	default: LOGA("??"); break;
	}

	// *グラフィックスバインディングを指定して) セッションを作成
	const auto GB = XrGraphicsBindingD3D12KHR({
		.type = XR_TYPE_GRAPHICS_BINDING_D3D12_KHR,
		.next = XR_NULL_HANDLE,
		.device = DxDevice,
		.queue = DxQueue,
		});
	const XrSessionCreateInfo SCI = {
		.type = XR_TYPE_SESSION_CREATE_INFO,
		.next = &GB,
		.createFlags = 0,
		.systemId = XrSystemId,
	};
	XR_VERIFY(xrCreateSession(XrInstance, &SCI, &XrSession));
	LOGA("[xrCreateSession]\n");
}
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
void OpenXR::CreateSession(VkInstance VkInstance, VkPhysicalDevice VkPhysicalDevice, VkDevice VkDevice, uint32_t VkQueueFamilyIndex, uint32_t VkQueueIndex)
{
	//!< グラフィックス要件をチェック (セッション開始前に必要)
	XrGraphicsRequirementsVulkanKHR GR = {
		.type = XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN_KHR,
		.next = XR_NULL_HANDLE,
		.minApiVersionSupported = XR_MAKE_VERSION(1, 0, 0),
		.maxApiVersionSupported = XR_MAKE_VERSION(1, 3, 0),
	};
	PFN_xrGetVulkanGraphicsRequirementsKHR GetGraphicsRequirements = nullptr;
	XR_VERIFY(xrGetInstanceProcAddr(XrInstance, "xrGetVulkanGraphicsRequirementsKHR", reinterpret_cast<PFN_xrVoidFunction*>(&GetGraphicsRequirements)));
	XR_VERIFY(GetGraphicsRequirements(XrInstance, SystemId, &GR)));
	
	const auto GB = XrGraphicsBindingVulkanKHR({
		.type = XR_TYPE_GRAPHICS_BINDING_VULKAN_KHR,
		.next = XR_NULL_HANDLE,
		.instance = VkInstance,
		.physicalDevice = VkPhysicalDevice, .device = VkDevice,
		.queueFamilyIndex = VkQueueFamilyIndex, .queueIndex = VkQueueIndex,
	});
	const XrSessionCreateInfo SCI = {
		.type = XR_TYPE_SESSION_CREATE_INFO,
		.next = &GB
		.createFlags = 0,
		.systemId = SystemId,
	};
	XR_VERIFY(xrCreateSession(Instance, &SCI, &Session));
}
#endif

void OpenXR::CreateXrReferenceSpace()
{
	//!< 原点と座標の向きの基準となる空間を作成する
	constexpr XrReferenceSpaceCreateInfo RSCI = {
		.type = XR_TYPE_REFERENCE_SPACE_CREATE_INFO,
		.next = XR_NULL_HANDLE,
		.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL,
		.poseInReferenceSpace = {
			.orientation = { 0.0f, 0.0f, 0.0f, 1.0f },
			.position = { 0.0f, 0.0f, 0.0f }
		}
	};
	XR_VERIFY(xrCreateReferenceSpace(XrSession, &RSCI, &XrReferenceSpace));
	LOGA("[xrCreateReferenceSpace]\n");
}

void OpenXR::CreateXrViews()
{
	// ビュー構成を列挙
	constexpr auto ViewType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
	uint32_t ConfigCount = 0;
	XR_VERIFY(xrEnumerateViewConfigurations(XrInstance, XrSystemId, ConfigCount, &ConfigCount, nullptr));
	std::vector<XrViewConfigurationType> ConfigurationTypes(ConfigCount);
	XR_VERIFY(xrEnumerateViewConfigurations(XrInstance, XrSystemId, ConfigCount, &ConfigCount, std::data(ConfigurationTypes)));
	LOGA("[xrEnumerateViewConfigurations]\n");
	for (const auto& i : ConfigurationTypes) {
		LOGA(std::data(std::format("\t{}\n", ToString(i))));
	}

	// ビュー構成に含まれるビューの情報
	uint32_t ViewCount = 0;
	XR_VERIFY(xrEnumerateViewConfigurationViews(XrInstance, XrSystemId, XrViewConfigType, ViewCount, &ViewCount, nullptr));
	XrConfigurationViews.resize(ViewCount, {.type = XR_TYPE_VIEW_CONFIGURATION_VIEW });
	XR_VERIFY(xrEnumerateViewConfigurationViews(XrInstance, XrSystemId, XrViewConfigType, ViewCount, &ViewCount, std::data(XrConfigurationViews)));
	LOGA("[xrEnumerateViewConfigurationViews]\n");
	for (const auto& i : XrConfigurationViews) {
		LOGA(std::data(std::format("\t.recommendedImageRectWidth x .recommendedImageRectHeight x .recommendedSwapchainSampleCount = {} x {} x {}\n", i.recommendedImageRectWidth, i.recommendedImageRectHeight, i.recommendedSwapchainSampleCount)));
	}
}

void OpenXR::CreateXrSwapchain(const int64_t PreferredFormat)
{
	// スワップチェインのフォーマットを列挙
	uint32_t FormatCount = 0;
	XR_VERIFY(xrEnumerateSwapchainFormats(XrSession, FormatCount, &FormatCount, nullptr));
	std::vector<int64_t> SwapchainFormats(FormatCount);
	XR_VERIFY(xrEnumerateSwapchainFormats(XrSession, FormatCount, &FormatCount, std::data(SwapchainFormats)));
	LOGA("[xrEnumerateSwapchainFormats]\n");
	if (FormatCount > 0) {
		XrSwapchainFormat = SwapchainFormats[0];
	}

	int64_t XrDepthFormat = -1;
	for (auto i : SwapchainFormats) {
#if defined(XR_USE_GRAPHICS_API_D3D12)
		const auto Format = static_cast<DXGI_FORMAT>(i);
		const auto Sel = PreferredFormat == i ? "R" : " ";
		switch (Format) {
		case DXGI_FORMAT_R8G8B8A8_UNORM:
			LOGA(std::data(std::format("\t{} DXGI_FORMAT_R8G8B8A8_UNORM\n", Sel)));
			break;
		case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
			LOGA(std::data(std::format("\t{} DXGI_FORMAT_R8G8B8A8_UNORM_SRGB\n", Sel)));
			break;
		case DXGI_FORMAT_B8G8R8A8_UNORM:
			LOGA(std::data(std::format("\t{} DXGI_FORMAT_B8G8R8A8_UNORM\n", Sel)));
			break;
		case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
			LOGA(std::data(std::format("\t{} DXGI_FORMAT_B8G8R8A8_UNORM_SRGB\n", Sel)));
			break;

		case DXGI_FORMAT_D32_FLOAT:
			LOGA(std::data(std::format("\t{} DXGI_FORMAT_D32_FLOAT\n", Sel)));
			if (XrDepthFormat == -1) {
				XrDepthFormat = Format;
			}
			break;
		case DXGI_FORMAT_D24_UNORM_S8_UINT:
			LOGA(std::data(std::format("\t{} DXGI_FORMAT_D24_UNORM_S8_UINT\n", Sel)));
			if (XrDepthFormat == -1) {
				XrDepthFormat = Format;
			}
			break;

		default: LOGA(std::data(std::format("\t{}\n", i))); break;
		}
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
		const auto Format = static_cast<VkFormat>(i);
		LOGA(std::data(std::format("\t{}\n", i)));
#endif
		if (i == PreferredFormat) {
			XrSwapchainFormat = i;
		}
	}

	// スワップチェインの作成
	const auto& View = XrConfigurationViews[0];
	const XrSwapchainCreateInfo SCI = {
		.type = XR_TYPE_SWAPCHAIN_CREATE_INFO,
		.next = nullptr,
		.createFlags = 0,
		.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT,
		.format = XrSwapchainFormat,
		.sampleCount = View.recommendedSwapchainSampleCount,
		// サイドバイサイドにするためスワップチェインの幅は加算した合計値とする
		.width = std::ranges::fold_left(XrConfigurationViews, 0, [](uint32_t sum, const XrViewConfigurationView& rhs) { return sum + rhs.recommendedImageRectWidth; }),
		.height = View.recommendedImageRectHeight,
		.faceCount = 1,
		.arraySize = 1,
		.mipCount = 1,
	};
	XR_VERIFY(xrCreateSwapchain(XrSession, &SCI, &XrSwapchains.emplace_back()));
	LOGA("[xrCreateSwapchain]\n");
	// 画像の枠を用意しておく
	XrImages.resize(std::size(XrSwapchains));

#if defined(XR_USE_GRAPHICS_API_D3D12)
	if (XrDepthFormat != -1) {
		DepthFormat = static_cast<DXGI_FORMAT>(XrDepthFormat);
	}
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
	if (XrDepthFormat != -1) {
		DepthFormat = static_cast<VkFormat>(XrDepthFormat);
	}
#endif
	// スワップチェイン (深度) の作成
	if(XrDepthFormat != -1) {
		const XrSwapchainCreateInfo SCI = {
			.type = XR_TYPE_SWAPCHAIN_CREATE_INFO,
			.next = nullptr,
			.createFlags = 0,
			.usageFlags = XR_SWAPCHAIN_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
			.format = XrDepthFormat,
			.sampleCount = View.recommendedSwapchainSampleCount,
			// サイドバイサイドにするためスワップチェインの幅は加算した合計値とする
			.width = std::ranges::fold_left(XrConfigurationViews, 0, [](uint32_t sum, const XrViewConfigurationView& rhs) { return sum + rhs.recommendedImageRectWidth; }),
			.height = View.recommendedImageRectHeight,
			.faceCount = 1,
			.arraySize = 1,
			.mipCount = 1,
		};
		XR_VERIFY(xrCreateSwapchain(XrSession, &SCI, &XrDepthSwapchains.emplace_back()));
		LOGA("[xrCreateSwapchain (Depth)]\n");
		XrDepthImages.resize(std::size(XrDepthSwapchains));
	}
}
void OpenXR::GetXrSwapchainImage() 
{
	// スワップチェイン画像を取得
	for (auto i = 0; i < std::size(XrSwapchains); ++i) {
		const auto& Swapchain = XrSwapchains[i];
		uint32_t ImageCount = 0;
		XR_VERIFY(xrEnumerateSwapchainImages(Swapchain, ImageCount, &ImageCount, nullptr));
		auto& Images = XrImages[i];
		Images.resize(ImageCount);
		XR_VERIFY(xrEnumerateSwapchainImages(Swapchain, ImageCount, &ImageCount, reinterpret_cast<XrSwapchainImageBaseHeader*>(std::data(Images))));
		LOGA(std::data(std::format("[xrEnumerateSwapchainImages][{}]\n", i)));
		LOGA(std::data(std::format("\t{}\n", ImageCount)));

		for (auto& j : Images) {
#if defined(XR_USE_GRAPHICS_API_D3D12)
			j.type = XrStructureType::XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR;
#elif defined(XR_USE_GRAPHICS_API_VULKAN)
			j.type = XrStructureType::XR_TYPE_SWAPCHAIN_IMAGE_VULKAN_KHR;
#endif
		}
	}
	// スワップチェイン画像 (深度) を取得
	for (auto i = 0; i < std::size(XrDepthSwapchains); ++i) {
		const auto& Swapchain = XrDepthSwapchains[i];
		uint32_t ImageCount = 0;
		XR_VERIFY(xrEnumerateSwapchainImages(Swapchain, ImageCount, &ImageCount, nullptr));
		auto& Images = XrDepthImages[i];
		Images.resize(ImageCount);
		XR_VERIFY(xrEnumerateSwapchainImages(Swapchain, ImageCount, &ImageCount, reinterpret_cast<XrSwapchainImageBaseHeader*>(std::data(Images))));
		LOGA(std::data(std::format("[xrEnumerateSwapchainImages (Depth)][{}]\n", i)));
		LOGA(std::data(std::format("\t{}\n", ImageCount)));
	}

	// 透視投影ビューを作成
	XrProjectionViews.resize(std::size(XrConfigurationViews));
	for (auto i = 0; i < std::size(XrProjectionViews); i++) {
		const auto& CV = XrConfigurationViews[i];
		XrProjectionViews[i] = XrCompositionLayerProjectionView({
			.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW,
			.next = XR_NULL_HANDLE,
			.pose = XrPosef({ .orientation = XrQuaternionf({ .x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f }), .position = XrVector3f({ .x = 0.0f, .y = 0.0f, .z = 0.0f }) }),
			.fov = XrFovf({ .angleLeft = 0.0f, .angleRight = 0.0f, .angleUp = 0.0f, .angleDown = 0.0f }),
			.subImage = XrSwapchainSubImage({
				.swapchain = XrSwapchains[0],
				.imageRect = XrRect2Di({
					.offset = XrOffset2Di({ .x = i == 0 ? 0 : static_cast<const int32_t>(CV.recommendedImageRectWidth), .y = 0 }),
					.extent = XrExtent2Di({ .width = static_cast<const int32_t>(CV.recommendedImageRectWidth), .height = static_cast<const int32_t>(CV.recommendedImageRectHeight) })
				}),
				.imageArrayIndex = 0,
			}),
			});
		LOGA(std::data(std::format("[XrCompositionLayerProjectionView][{}]\n", i)));
	}

	// 深度情報を作成
	if(!std::empty(XrDepthSwapchains)) {
		XrDepthInfos.resize(std::size(XrConfigurationViews));
		for (auto i = 0; i < std::size(XrDepthInfos); i++) {
			const auto& CV = XrConfigurationViews[i];
			XrDepthInfos[i] = XrCompositionLayerDepthInfoKHR({
				.type = XR_TYPE_COMPOSITION_LAYER_DEPTH_INFO_KHR,
				.next = XR_NULL_HANDLE,
				.subImage = XrSwapchainSubImage({
					.swapchain = XrDepthSwapchains[0],
					.imageRect = XrRect2Di({
						.offset = XrOffset2Di({ .x = i == 0 ? 0 : static_cast<const int32_t>(CV.recommendedImageRectWidth), .y = 0 }),
						.extent = XrExtent2Di({ .width = static_cast<int32_t>(CV.recommendedImageRectWidth), .height = static_cast<int32_t>(CV.recommendedImageRectHeight) })
					}),
					.imageArrayIndex = 0,
				}),
				.minDepth = 0.0f,
				.maxDepth = 1.0f,
				.nearZ = 0.1f,
				.farZ = 100.0f,
				});
			LOGA(std::data(std::format("[XrCompositionLayerDepthInfoKHR][{}]\n", i)));
		}
	}
	else {
		// xrEnumerateSwapchainFormats() が深度フォーマットを返さない場合、自前で作る (返さない場合でも正常な挙動)
		CreateXrDepthImages();
	}
}

void OpenXR::BeginXrSession()
{
	// セッションの開始
	const XrSessionBeginInfo SBI = {
		.type = XR_TYPE_SESSION_BEGIN_INFO,
		.next = XR_NULL_HANDLE,
		.primaryViewConfigurationType = XrViewConfigType,
	};
	XR_VERIFY(xrBeginSession(XrSession, &SBI));
	LOGA("[xrBeginSession]\n");
}
void OpenXR::EndXrSession()
{
	// セッションの終了リクエスト
	XR_VERIFY(xrRequestExitSession(XrSession));
	// XR_SESSION_STATE_STOPPING になるのを待つ
	WaitXrSessionState(XR_SESSION_STATE_STOPPING);
	LOGA("[xrRequestExitSession]\n");

	// セッションの終了
	XR_VERIFY(xrEndSession(XrSession));
	// XR_SESSION_STATE_EXITING になるのを待つ
	WaitXrSessionState(XR_SESSION_STATE_EXITING);
	LOGA("[xrEndSession]\n");
}

void OpenXR::PollXrEvent()
{
	// イベントがあれば消化する
	XrEventDataBuffer EDB = { .type = XR_TYPE_EVENT_DATA_BUFFER, .next = XR_NULL_HANDLE };
	while (XR_SUCCESS == xrPollEvent(XrInstance, &EDB)) {
		char Buf[XR_MAX_STRUCTURE_NAME_SIZE];
		xrStructureTypeToString(XrInstance, EDB.type, Buf);
		LOGA(std::data(std::format("[xrPollEvent] {}\n", Buf)));
		switch (EDB.type) {
		case XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED:
			XrSessionState = reinterpret_cast<XrEventDataSessionStateChanged*>(&EDB)->state;
			LOGA(std::data(std::format("\t{}\n", ToString(XrSessionState))));
			switch (XrSessionState) {
			case XR_SESSION_STATE_STOPPING:
				return;
			}
			break;
		}
	}
}

void  OpenXR::BeginXrFrame() 
{
#ifdef PERFORMANCE_COUNTER
	PerfCounter.OnStart();
#endif

	constexpr XrFrameWaitInfo FWI = { .type = XR_TYPE_FRAME_WAIT_INFO, .next = XR_NULL_HANDLE };
	XR_VERIFY(xrWaitFrame(XrSession, &FWI, &XrFrameState));
	//LOGA("[xrWaitFrame]\n");

	const XrViewLocateInfo VLI = {
		.type = XR_TYPE_VIEW_LOCATE_INFO,
		.next = XR_NULL_HANDLE,
		.viewConfigurationType = XrViewConfigType,
		.displayTime = XrFrameState.predictedDisplayTime,
		.space = XrReferenceSpace,
	};
	XrViewState VS = {
		.type = XR_TYPE_VIEW_STATE,
		.next = XR_NULL_HANDLE,
	};
	auto ViewNum = static_cast<uint32_t>(std::size(XrConfigurationViews));
	XrViews.resize(ViewNum, { .type = XR_TYPE_VIEW, .next = XR_NULL_HANDLE });
	XR_VERIFY(xrLocateViews(XrSession, &VLI, &VS, ViewNum, &ViewNum, std::data(XrViews)));
	//LOGA("[xrLocateViews]\n");

	//!< フレーム開始
	const XrFrameBeginInfo FBI = { .type = XR_TYPE_FRAME_BEGIN_INFO, .next = XR_NULL_HANDLE };
	XR_VERIFY(xrBeginFrame(XrSession, &FBI));
	//LOGA("[xrBeginFrame]\n");
}
void  OpenXR::EndXrFrame() 
{
	// フレーム終了
	const XrCompositionLayerProjection CLP = {
		.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION,
		.next = XR_NULL_HANDLE,
		.layerFlags = 0,
		.space = XrReferenceSpace,
		.viewCount = static_cast<uint32_t>(std::size(XrProjectionViews)), .views = std::data(XrProjectionViews),
	};
	const std::array CLPs = { reinterpret_cast<const XrCompositionLayerBaseHeader*>(&CLP) };
	const XrFrameEndInfo FEI = {
		.type = XR_TYPE_FRAME_END_INFO,
		.next = XR_NULL_HANDLE,
		.displayTime = XrFrameState.predictedDisplayTime,
		.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE,
		.layerCount = static_cast<uint32_t>(std::size(CLPs)), .layers = std::data(CLPs)
	};
	XR_VERIFY(xrEndFrame(XrSession, &FEI));
	//LOGA("[xrEndFrame]\n");

#ifdef PERFORMANCE_COUNTER
	PerfCounter.OnEnd();
#endif
}
void OpenXR::WaitSwapchainXr(const uint32_t Index) 
{
	const auto HasDepth = !std::empty(XrDepthSwapchains);

	constexpr XrSwapchainImageWaitInfo SIWI = {
		.type = XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO,
		.next = XR_NULL_HANDLE,
		.timeout = 1000,
	};
	XR_VERIFY(xrWaitSwapchainImage(XrSwapchains[Index], &SIWI));
	if (HasDepth) {
		XR_VERIFY(xrWaitSwapchainImage(XrDepthSwapchains[Index], &SIWI));
	}
}
void OpenXR::UpdateXr()
{
	BeginXrFrame();
	{
		const auto HasDepth = !std::empty(XrDepthSwapchains);
		for (auto i = 0; i < std::size(XrSwapchains); ++i) {
			const auto& Swapchain = XrSwapchains[i];

			// 利用可能な画像のインデックスを取得
			constexpr XrSwapchainImageAcquireInfo SIAI = {
				.type = XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO,
				.next = XR_NULL_HANDLE,
			};
			//uint32_t Index;
			XR_VERIFY(xrAcquireSwapchainImage(Swapchain, &SIAI, &XrSwapchainImageIndex));

			// 画像が利用可能になるのを待つ
			WaitSwapchainXr(i);

			XrProjectionViews[0].fov = XrViews[0].fov;
			XrProjectionViews[1].fov = XrViews[1].fov;
			XrProjectionViews[0].pose = XrViews[0].pose;
			XrProjectionViews[1].pose = XrViews[1].pose;

			SubmitDrawCommandXr(XrSwapchainImageIndex);

			WaitDrawCommandXr();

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
	EndXrFrame();
}

void OpenXR::DestroyXr()
{
	for (auto& i : XrDepthSwapchains) {
		XR_VERIFY(xrDestroySwapchain(i));
	}
	XrDepthSwapchains.clear();
	for (auto& i : XrSwapchains) {
		XR_VERIFY(xrDestroySwapchain(i));
	}
	XrSwapchains.clear();
	LOGA("[xrDestroySwapchain]\n");

	if (XrReferenceSpace != XR_NULL_HANDLE) {
		XR_VERIFY(xrDestroySpace(XrReferenceSpace));
		LOGA("[xrDestroySpace]\n");
	}

	if (XrSession != XR_NULL_HANDLE) {
		XR_VERIFY(xrDestroySession(XrSession));
		XrSession = XR_NULL_HANDLE;
		LOGA("[xrDestroySession]\n");
	}

	if (XrInstance != XR_NULL_HANDLE) {
		XR_VERIFY(xrDestroyInstance(XrInstance));
		XrInstance = XR_NULL_HANDLE;
		LOGA("[xrDestroyInstance]\n");
	}

	XrReferenceSpace = XR_NULL_HANDLE;
	XrSessionState = XR_SESSION_STATE_UNKNOWN;
}
