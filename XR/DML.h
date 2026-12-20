#pragma once

#include "DX.h"

#pragma warning(push)
#pragma warning(disable:4819)
#include <onnxruntime_cxx_api.h>
#pragma warning(pop)
#include <dml_provider_factory.h>

#include <DirectML.h>

class DML 
{
public:
	DML() {}

	virtual Ort::Session Init(winrt::com_ptr<ID3D12Device5> DxDevice, winrt::com_ptr<ID3D12CommandQueue> DxCommandQueue);
	virtual void Run(Ort::Session& Session);

	winrt::com_ptr<IDMLDevice> DmlDevice;
	const OrtDmlApi* OrtDmlApi = nullptr;

	winrt::com_ptr<ID3D12Resource> InBuffer;
	winrt::com_ptr<ID3D12Resource> OutBuffer;
};