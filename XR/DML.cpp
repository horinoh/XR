#include "DML.h"

#pragma comment(lib, "DirectML.lib")

Ort::Session DML::Init(winrt::com_ptr<ID3D12Device5> DxDevice, winrt::com_ptr<ID3D12CommandQueue> DxCommandQueue)
{
	// DML デバイスを作成
#ifdef _DEBUG
	DX_VERIFY(DMLCreateDevice(DxDevice.get(), DML_CREATE_DEVICE_FLAG_DEBUG, IID_PPV_ARGS(&DmlDevice)));
#else
	DX_VERIFY(DMLCreateDevice(DxDevice.get(), DML_CREATE_DEVICE_FLAG_NONE, IID_PPV_ARGS(&DmlDevice)));
#endif

	// セッションを作成 (depth_anything_v2_vits.onnx を使用)
	Ort::SessionOptions SessionOptions;
	SessionOptions.DisableMemPattern();
	SessionOptions.SetExecutionMode(ExecutionMode::ORT_SEQUENTIAL);

	Ort::ThrowOnError(Ort::GetApi().GetExecutionProviderApi("DML", ORT_API_VERSION, reinterpret_cast<const void**>(&OrtDmlApi)));
	OrtDmlApi->SessionOptionsAppendExecutionProvider_DML1(SessionOptions, DmlDevice.get(), DxCommandQueue.get());

	return Ort::Session(Ort::Env(ORT_LOGGING_LEVEL_WARNING, "DepthAnythingDX12"), L"depth_anything_v2_vits.onnx", SessionOptions);
}

// テクスチャを前処理して InBuffer へ準備しておく
// 処理後 OutBuffer を後処理して深度テクスチャを取得する
void DML::Run(Ort::Session& Session)
{
	void* DmlInputAlloc = nullptr;
	void* DmlOutputAlloc = nullptr;
	OrtDmlApi->CreateGPUAllocationFromD3DResource(InBuffer.get(), &DmlInputAlloc);
	OrtDmlApi->CreateGPUAllocationFromD3DResource(OutBuffer.get(), &DmlOutputAlloc);

	Ort::MemoryInfo MemoryInfo("DML", OrtAllocatorType::OrtDeviceAllocator, 0, OrtMemType::OrtMemTypeDefault);

	// パッチサイズ 14 の為、W, H は 14 の倍数
	const std::vector<int64_t> InputShape = { 1, 3, 518, 518 };
	const auto InputBytes = sizeof(float) * std::ranges::fold_left(InputShape, 1, std::multiplies<>{});
	const std::vector<int64_t> OutputShape = { 1, 518, 518 };
	const auto OnputBytes = sizeof(float) * std::ranges::fold_left(OutputShape, 1, std::multiplies<>{});

	// テンソルを作成
	Ort::Value InputTensor = Ort::Value::CreateTensor(MemoryInfo, DmlInputAlloc, InputBytes, std::data(InputShape), std::size(InputShape), ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT);
	Ort::Value OutputTensor = Ort::Value::CreateTensor(MemoryInfo, DmlOutputAlloc, OnputBytes, std::data(OutputShape), std::size(OutputShape), ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT);

	// バインドして推論実行
	Ort::IoBinding Binding(Session);
	Binding.BindInput("input", InputTensor);
	Binding.BindOutput("output", OutputTensor);

	Session.Run(Ort::RunOptions{ nullptr }, Binding);
}