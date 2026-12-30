#include "SRD.h"

#ifdef USE_SRD
SRD::SRD() 
{
	sony::oz::xr_runtime::LinkXrLibrary(SrdPlatformId);
	sony::openxr::extension::LinkXrLibrary();
	LOGA("[LinkXrLibrary]\n");
}
SRD::~SRD()
{
	sony::openxr::extension::UnlinkXrLibrary();
	sony::oz::xr_runtime::UnlinkXrLibrary();
	LOGA("[UnlinkXrLibrary]\n");
}

void SRD::EnumerateSrdDevice()
{
	// デバイスの列挙
	uint64_t DeviceCount = 0;
	SRD_VERIFY(sony::oz::xr_runtime::GetDeviceNum(SrdPlatformId, &DeviceCount));
	// 末尾に Deviceless が入る為、デバイスが見つからない場合でも 1 が返る、見つかった場合には 2 以上が返る
	SrdDeviceInfos.resize(DeviceCount);
	SRD_VERIFY(sony::oz::xr_runtime::EnumerateDevices(SrdPlatformId, DeviceCount, std::data(SrdDeviceInfos)));
	LOGA("[sony::oz::xr_runtime::EnumerateDevices]\n");
	for (const auto& i : SrdDeviceInfos) {
		LOGA("[SonyOzDeviceInfo]\n");
		LOGA(std::data(std::format("\t.device_index = {}\n", i.device_index)));
		LOGA(std::data(std::format("\t.device_serial_number = {}\n", i.device_serial_number)));
		LOGA(std::data(std::format("\t.product_id = {}\n", i.product_id)));
		LOGA("\t.target_monitor_rectangle\n");
		LOGA(std::data(std::format("\t\t.left, .top, .right, .bottom = {}, {}, {}, {}\n", i.target_monitor_rectangle.left, i.target_monitor_rectangle.top, i.target_monitor_rectangle.right, i.target_monitor_rectangle.bottom)));
		LOGA("\t.primary_monitor_rectangle\n");
		LOGA(std::data(std::format("\t\t.left, .top, .right, .bottom = {}, {}, {}, {}\n", i.primary_monitor_rectangle.left, i.primary_monitor_rectangle.top, i.primary_monitor_rectangle.right, i.primary_monitor_rectangle.bottom)));
		if (i.product_id == std::string("ELF-MN1")) {
			//SrdPanelIndex = sony::oz::xr_runtime::SupportDevice::ELF_MN1; // SrdPanelSpecs[] のインデックス
		}
	}
}
void SRD::EnumerateSrdPanelSpecs() 
{
	// パネルスペックの列挙
	int32_t PanelSpecCount = 0;
	sony::oz::xr_runtime::GetPanelSpecOfSupportedDevices(SrdPlatformId, nullptr, &PanelSpecCount);
	SrdPanelSpecs.resize(PanelSpecCount);
	sony::oz::xr_runtime::GetPanelSpecOfSupportedDevices(SrdPlatformId, std::data(SrdPanelSpecs), nullptr);
	LOGA(std::data(std::format("[sony::oz::xr_runtime::supported_panel_spec] PanelSpecCount = {}\n", PanelSpecCount)));
	for (const auto& i : SrdPanelSpecs) {
		LOGA(std::data(std::format("\t.device_name = {}\n", i.device_name)));
		LOGA(std::data(std::format("\t.width = {}\n", i.width)));
		LOGA(std::data(std::format("\t.height = {}\n", i.height)));
		LOGA(std::data(std::format("\t.angle = {}\n", i.angle)));
	}
}
#endif