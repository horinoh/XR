#include "DML.h"

#pragma comment(lib, "DirectML.lib")

Ort::Session DML::Init(winrt::com_ptr<ID3D12Device5> DxDevice, winrt::com_ptr<ID3D12CommandQueue> DxCommandQueue, const wchar_t* ModelPath)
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

	return Ort::Session(Ort::Env(ORT_LOGGING_LEVEL_WARNING, "DepthAnythingDX12"), ModelPath, SessionOptions);
}
// 
// テクスチャを前処理して InBuffer へ準備しておく
// InputTensor に対して D3D12_RESOURCE_BARRIER_TYPE_UAV を発行
// Run()
// 処理後 OutputTensor を後処理して深度テクスチャを取得する
// UNORDERED_ACCESS 状態になっているため、SRV として読む前に UNORDERED_ACCESS -> PIXEL_SHADER_RESOURCE  への遷移バリアを入れる
void DML::Run(Ort::Session& Session,
	winrt::com_ptr<ID3D12Resource> InBuffer, const std::vector<int64_t>& InShape,
	winrt::com_ptr<ID3D12Resource> OutBuffer, const std::vector<int64_t>& OutShape)
{
	Ort::MemoryInfo MemoryInfo("DML", OrtAllocatorType::OrtDeviceAllocator, 0, OrtMemType::OrtMemTypeDefault);

	// DX12 リソースを DML リソースハンドルへラップ
	void* DmlInput = nullptr;
	void* DmlOutput = nullptr;
	OrtDmlApi->CreateGPUAllocationFromD3DResource(InBuffer.get(), &DmlInput);
	OrtDmlApi->CreateGPUAllocationFromD3DResource(OutBuffer.get(), &DmlOutput);

	// DX12 リソースのラップにより、テンソルを作成
	const auto InputBytes = sizeof(float) * std::ranges::fold_left(InShape, 1, std::multiplies<>{});
	const auto OnputBytes = sizeof(float) * std::ranges::fold_left(OutShape, 1, std::multiplies<>{});
	Ort::Value InputTensor = Ort::Value::CreateTensor(MemoryInfo, DmlInput, InputBytes, std::data(InShape), std::size(InShape), ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT);
	Ort::Value OutputTensor = Ort::Value::CreateTensor(MemoryInfo, DmlOutput, OnputBytes, std::data(OutShape), std::size(OutShape), ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT);

	// テンソルをバインド
	Ort::IoBinding Binding(Session);
	Binding.BindInput("input", InputTensor);
	Binding.BindOutput("output", OutputTensor);

	// 推論実行
	Session.Run(Ort::RunOptions{ nullptr }, Binding);
}