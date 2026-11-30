#pragma once

#include "OpenXR.h"

#ifdef USE_SRD
#include <vector>

#include <srd_openxr_api_wrapper.h>
#include <srd_openxr_library_loader.h>
#pragma warning(push)
#pragma warning(disable:4819)
#include <misc_util_wrapper.h>
#include <xr_api_wrapper.h>
#pragma warning(pop)

#ifdef _DEBUG
#define SRD_VERIFY(_X) if(SonyOzResult::SUCCESS != (_X)) { __debugbreak(); }
#else
#define SRD_VERIFY(_X) (_X)
#endif

class SRD
{
public:
	SRD();
	virtual ~SRD();

	virtual void EnumerateSrdDevice();
	virtual void EnumerateSrdPanelSpecs();

protected:
	static constexpr SonyOzPlatformId SrdPlatformId = "Spatial Reality Display";
	std::vector<SonyOzDeviceInfo> SrdDeviceInfos;
	std::vector<sony::oz::xr_runtime::supported_panel_spec> SrdPanelSpecs;
	sony::oz::xr_runtime::SupportDevice SrdPanelIndex;
};
#endif