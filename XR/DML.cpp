#include <format>

#include "DML.h"

#pragma comment(lib, "DirectML.lib")

Ort::Session DML::Init(winrt::com_ptr<ID3D12Device5> DxDevice, ID3D12CommandQueue* DxCommandQueue, const wchar_t* ModelPath)
{
	LOGW(std::data(std::format(L"[DML] Model = \"{}\"\n", ModelPath)));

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
	OrtDmlApi->SessionOptionsAppendExecutionProvider_DML1(SessionOptions, DmlDevice.get(), DxCommandQueue);

	auto Session = Ort::Session(Ort::Env(ORT_LOGGING_LEVEL_WARNING, "DepthAnythingDX12"), ModelPath, SessionOptions);
		
	// 入出力名、形状を取得
	Ort::AllocatorWithDefaultOptions Allocator;
	assert(1 == Session.GetInputCount() && ""); // 1 つ想定
	{
		DmlInputName = Session.GetInputNameAllocated(0, Allocator).get();
		LOGA(std::data(std::format("[DML]\tInputName = \"{}\"\n", DmlInputName)));

		const auto TypeInfo = Session.GetInputTypeInfo(0);
		const auto TensorInfo = TypeInfo.GetTensorTypeAndShapeInfo();
		DmlInputShape = TensorInfo.GetShape();
		LOGA("[DML]\tInputShape = {");
		for (auto i : DmlInputShape) {
			LOGA(std::data(std::format(" {},", i)));
		}
		LOGA("}\n");
	}
	assert(1 == Session.GetOutputCount() && ""); // 1 つ想定
	{
		DmlOutputName = Session.GetOutputNameAllocated(0, Allocator).get();
		LOGA(std::data(std::format("[DML]\tOutputName = \"{}\"\n", DmlOutputName)));

		const auto TypeInfo = Session.GetOutputTypeInfo(0);
		const auto TensorInfo = TypeInfo.GetTensorTypeAndShapeInfo();
		DmlOutputShape = TensorInfo.GetShape();
		LOGA("[DML]\tOutputShape = {");
		for (auto i : DmlOutputShape) {
			LOGA(std::data(std::format(" {},", i)));
		}
		LOGA("}\n");
	}

	return Session;
}

void DML::Run(Ort::Session& Session, ID3D12Resource* InBuffer, ID3D12Resource* OutBuffer)
{
	Ort::MemoryInfo MemoryInfo("DML", OrtAllocatorType::OrtDeviceAllocator, 0, OrtMemType::OrtMemTypeDefault);

	// DX12 リソースを DML リソースハンドルへラップ
	void* DmlInput = nullptr;
	void* DmlOutput = nullptr;
	OrtDmlApi->CreateGPUAllocationFromD3DResource(InBuffer, &DmlInput);
	OrtDmlApi->CreateGPUAllocationFromD3DResource(OutBuffer, &DmlOutput);

	// DX12 リソースのラップにより、テンソルを作成
	const auto InputBytes = sizeof(float) * std::ranges::fold_left(DmlInputShape, 1, std::multiplies<>{});
	const auto OnputBytes = sizeof(float) * std::ranges::fold_left(DmlOutputShape, 1, std::multiplies<>{});
	Ort::Value InputTensor = Ort::Value::CreateTensor(MemoryInfo, DmlInput, InputBytes, std::data(DmlInputShape), std::size(DmlInputShape), ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT);
	Ort::Value OutputTensor = Ort::Value::CreateTensor(MemoryInfo, DmlOutput, OnputBytes, std::data(DmlOutputShape), std::size(DmlOutputShape), ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT);

	// ONNX グラフの入出力名にバインド
	Ort::IoBinding Binding(Session);
	
	Binding.BindInput(std::data(DmlInputName), InputTensor);
	Binding.BindOutput(std::data(DmlOutputName), OutputTensor);

	// 推論実行
	Session.Run(Ort::RunOptions{ nullptr }, Binding);
}