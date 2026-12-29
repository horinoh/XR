#pragma once

#include <string>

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

	virtual Ort::Session Init(winrt::com_ptr<ID3D12Device5> DxDevice, ID3D12CommandQueue* DxCommandQueue, const wchar_t* ModelPath);
	virtual void Run(Ort::Session& Session, ID3D12Resource* InBuffer, ID3D12Resource* OutBuffer);

	std::string DmlInputName;
	std::string DmlOutputName;
	std::vector<int64_t> DmlInputShape;
	std::vector<int64_t> DmlOutputShape;

	winrt::com_ptr<IDMLDevice> DmlDevice;
	const OrtDmlApi* OrtDmlApi = nullptr;
};