#pragma once

#include "Resource.h"

#if defined(XR_USE_GRAPHICS_API_D3D12)
#include "..\DX.h"
#endif
#include "..\OpenXR.h"
#include "..\SRD.h"
#include "..\XRDX.h"

#include "..\Capture.h"

class CaptureXRDX : public XRDX, public Capture
{
private:
	using Super = XRDX;

public:
	virtual void CreateDxGeometry() override {
		// 頂点バッファ
		struct Vertex {
			DirectX::XMFLOAT3 Pos;
			DirectX::XMFLOAT2 UV;
		};
		constexpr std::array Vertices = {
			Vertex({ -0.5f, 0.5f, 0.0f } ,{ 0.0f, 0.0f }),
			Vertex({ -0.5f, -0.5f, 0.0f } ,{ 0.0f, 1.0f }),
			Vertex({ 0.5f, 0.5f, 0.0f } ,{ 1.0f, 0.0f }),
			Vertex({ 0.5f, -0.5f, 0.0f } ,{ 1.0f, 1.0f }),
		};
		const auto VertexBufferSize = static_cast<const UINT>(TotalSizeOf(Vertices));
		auto& VB = DxVertexBuffers.emplace_back();
		DX::CreateDxDefaultResource(VB.first.put(), VertexBufferSize);
		VB.second = D3D12_VERTEX_BUFFER_VIEW({ .BufferLocation = VB.first->GetGPUVirtualAddress(), .SizeInBytes = VertexBufferSize, .StrideInBytes = sizeof(Vertices[0]) });

		winrt::com_ptr<ID3D12Resource> UploadVertex;
		DX::CreateDxUploadResource(UploadVertex.put(), VertexBufferSize, std::data(Vertices));

		// インデックスバッファ
		constexpr std::array Indices = { UINT32(0), UINT32(1), UINT32(2), UINT32(3) };
		const auto IndexBufferSize = static_cast<const UINT>(TotalSizeOf(Indices));
		auto& IB = DxIndexBuffers.emplace_back();
		DX::CreateDxDefaultResource(IB.first.put(), IndexBufferSize);
		IB.second = D3D12_INDEX_BUFFER_VIEW({ .BufferLocation = IB.first->GetGPUVirtualAddress(), .SizeInBytes = IndexBufferSize, .Format = DXGI_FORMAT_R32_UINT });

		winrt::com_ptr<ID3D12Resource> UploadIndex;
		DX::CreateDxUploadResource(UploadIndex.put(), IndexBufferSize, std::data(Indices));

		// インダイレクトバッファ
		const D3D12_DRAW_INDEXED_ARGUMENTS DIA = {
			.IndexCountPerInstance = static_cast<const UINT32>(std::size(Indices)),
			.InstanceCount = 2, // 左右分描画するので、インスタンス数は 2 とする
			.StartIndexLocation = 0,
			.BaseVertexLocation = 0,
			.StartInstanceLocation = 0
		};
		auto& ID = DxIndirectBuffers.emplace_back();
		DX::CreateDxDefaultResource(ID.first.put(), static_cast<const UINT>(sizeof(DIA)));
		constexpr std::array IADs = { D3D12_INDIRECT_ARGUMENT_DESC({ .Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED }), };
		const D3D12_COMMAND_SIGNATURE_DESC CSD = {
			.ByteStride = static_cast<const UINT>(sizeof(DIA)),
			.NumArgumentDescs = static_cast<const UINT>(std::size(IADs)), .pArgumentDescs = std::data(IADs),
			.NodeMask = 0
		};
		auto& CS = ID.second;
		DX_VERIFY(DxDevice->CreateCommandSignature(&CSD, nullptr, __uuidof(CS), CS.put_void()));

		winrt::com_ptr<ID3D12Resource> UploadIndirect;
		DX::CreateDxUploadResource(UploadIndirect.put(), static_cast<const UINT>(sizeof(DIA)), &DIA);

		// コピーコマンドを発行
		{
			const auto CA = DxCommandAllocators[0].get();
			const auto CL = DxCommandLists[0].get();
			DX_VERIFY(CL->Reset(CA, nullptr)); {
				auto& ResVertex = DxVertexBuffers[0].first;
				CL->CopyBufferRegion(ResVertex.get(), 0, UploadVertex.get(), 0, VertexBufferSize);

				auto& ResIndex = DxIndexBuffers[0].first;
				CL->CopyBufferRegion(ResIndex.get(), 0, UploadIndex.get(), 0, IndexBufferSize);

				auto& ResIndirect = DxIndirectBuffers[0].first;
				CL->CopyBufferRegion(ResIndirect.get(), 0, UploadIndirect.get(), 0, static_cast<const UINT64>(sizeof(DIA)));

				const std::array RBs = {
					D3D12_RESOURCE_BARRIER({
						.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
						.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE,
						.Transition = D3D12_RESOURCE_TRANSITION_BARRIER({
							.pResource = ResVertex.get(),
							.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
							.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST, .StateAfter = D3D12_RESOURCE_STATE_GENERIC_READ
						})
					}),
					D3D12_RESOURCE_BARRIER({
						.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
						.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE,
						.Transition = D3D12_RESOURCE_TRANSITION_BARRIER({
							.pResource = ResIndex.get(),
							.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
							.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST, .StateAfter = D3D12_RESOURCE_STATE_GENERIC_READ
						})
					}),
					D3D12_RESOURCE_BARRIER({
						.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
						.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE,
						.Transition = D3D12_RESOURCE_TRANSITION_BARRIER({
							.pResource = ResIndirect.get(),
							.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
							.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST, .StateAfter = D3D12_RESOURCE_STATE_GENERIC_READ
						})
					}),
				};
				CL->ResourceBarrier(static_cast<UINT>(std::size(RBs)), std::data(RBs));
			} DX_VERIFY(CL->Close());
			SubmitDxCommand(0);
			WaitForDxFence(DxCommandQueues[0].get(), DxFence.get());
		}
	}

	virtual void CreateDxTexture() override {
		DxTextures.emplace_back();

		DxStaticSamplerDescs.emplace_back(D3D12_STATIC_SAMPLER_DESC1({
			.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR,
			.AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP, .AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP, .AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP,
			.MipLODBias = 0.0f,
			.MaxAnisotropy = 0,
			.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER,
			.BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE,
			.MinLOD = 0.0f, .MaxLOD = 1.0f,
			.ShaderRegister = 0, .RegisterSpace = 0, .ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL,
			.Flags = D3D12_SAMPLER_FLAG_NONE
			}));
	}

	virtual void CreateDxRootSignature() override {
		// CBV b0
		constexpr std::array PerFrame_CBVs = {
			D3D12_DESCRIPTOR_RANGE1({
				.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV,
				.NumDescriptors = 1, .BaseShaderRegister = 0, .RegisterSpace = 0,
				.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE,
				.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND
			}),
		};
		// CBV b1
		constexpr std::array PerObject_CBVs = {
			D3D12_DESCRIPTOR_RANGE1({
				.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV,
				.NumDescriptors = 1, .BaseShaderRegister = 1, .RegisterSpace = 0,
				.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE,
				.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND
			}),
		};
		// SRV t0
		constexpr std::array SRVs = {
			D3D12_DESCRIPTOR_RANGE1({
				.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV,
				.NumDescriptors = 1, .BaseShaderRegister = 0, .RegisterSpace = 0,
#if false
				.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE,
#else
				.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_DESCRIPTORS_VOLATILE, // キャプチャで更新する為 (NONE だと静的 SRV になる)、毎フレームアップロードするより効率的
#endif
				.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND
			}),
		};
		const std::array RPs = {
			// フレーム毎 Cbv b0 (ViewProj)
			D3D12_ROOT_PARAMETER1({
				.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
				.DescriptorTable = D3D12_ROOT_DESCRIPTOR_TABLE1({ .NumDescriptorRanges = std::size(PerFrame_CBVs), .pDescriptorRanges = std::data(PerFrame_CBVs) }),
				.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX
			}),
			// オブジェクト毎 Cbv b1 (World)
			D3D12_ROOT_PARAMETER1({
				.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
				.DescriptorTable = D3D12_ROOT_DESCRIPTOR_TABLE1({ .NumDescriptorRanges = std::size(PerObject_CBVs), .pDescriptorRanges = std::data(PerObject_CBVs) }),
				.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX
			}),
			// カラー Srv t0
			D3D12_ROOT_PARAMETER1({
				.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
				.DescriptorTable = D3D12_ROOT_DESCRIPTOR_TABLE1({ .NumDescriptorRanges = std::size(SRVs), .pDescriptorRanges = std::data(SRVs) }),
				.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL
			}),
		};

		// スタティックサンプラ
		const std::array SSDs = { DxStaticSamplerDescs[0] };

		// シリアライズ (入力インプット、シェーダアクセスの指定)
		const D3D12_ROOT_SIGNATURE_DESC2 RSD = {
			.NumParameters = static_cast<const UINT>(std::size(RPs)), .pParameters = std::data(RPs),
			.NumStaticSamplers = static_cast<const UINT>(std::size(SSDs)), .pStaticSamplers = std::data(SSDs),
			.Flags =
			D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT |
			//D3D12_ROOT_SIGNATURE_FLAG_DENY_VERTEX_SHADER_ROOT_ACCESS |
			D3D12_ROOT_SIGNATURE_FLAG_DENY_DOMAIN_SHADER_ROOT_ACCESS |
			D3D12_ROOT_SIGNATURE_FLAG_DENY_HULL_SHADER_ROOT_ACCESS |
			D3D12_ROOT_SIGNATURE_FLAG_DENY_GEOMETRY_SHADER_ROOT_ACCESS |
			//D3D12_ROOT_SIGNATURE_FLAG_DENY_PIXEL_SHADER_ROOT_ACCESS |
			D3D12_ROOT_SIGNATURE_FLAG_DENY_AMPLIFICATION_SHADER_ROOT_ACCESS |
			D3D12_ROOT_SIGNATURE_FLAG_DENY_MESH_SHADER_ROOT_ACCESS,
		};
		// ルートシグネチャバージョンを取得
		D3D12_FEATURE_DATA_ROOT_SIGNATURE FDRS = { .HighestVersion = D3D_ROOT_SIGNATURE_VERSION_1_2 };
		DX_VERIFY(DxDevice->CheckFeatureSupport(D3D12_FEATURE_ROOT_SIGNATURE, reinterpret_cast<void*>(&FDRS), sizeof(FDRS)));
		const D3D12_VERSIONED_ROOT_SIGNATURE_DESC VRSD = { .Version = FDRS.HighestVersion, .Desc_1_2 = RSD, };
		winrt::com_ptr<ID3DBlob> Blob;
		winrt::com_ptr<ID3DBlob> ErrorBlob;
		DX_VERIFY(D3D12SerializeVersionedRootSignature(&VRSD, Blob.put(), ErrorBlob.put()));

		// ルートシグネチャを作成
		auto& RS = DxRootSignatures.emplace_back();
		DX_VERIFY(DxDevice->CreateRootSignature(0, Blob->GetBufferPointer(), Blob->GetBufferSize(), __uuidof(RS), RS.put_void()));
	}

	virtual void CreateDxPipelineState() override {
		// ルートシグネチャ
		const auto RS = DxRootSignatures[0].get();

		// シェーダー
		std::vector<winrt::com_ptr<ID3DBlob>> Blobs;
		DX_VERIFY(D3DReadFileToBlob(std::data((std::filesystem::path(".") / "CaptureXRDX.vs.cso").wstring()), Blobs.emplace_back().put()));
		DX_VERIFY(D3DReadFileToBlob(std::data((std::filesystem::path(".") / "CaptureXRDX.ps.cso").wstring()), Blobs.emplace_back().put()));
		const std::array SBCs = {
			D3D12_SHADER_BYTECODE({ .pShaderBytecode = Blobs[0]->GetBufferPointer(), .BytecodeLength = Blobs[0]->GetBufferSize() }),
			D3D12_SHADER_BYTECODE({ .pShaderBytecode = Blobs[1]->GetBufferPointer(), .BytecodeLength = Blobs[1]->GetBufferSize() }),
		};
		constexpr D3D12_SHADER_BYTECODE NullSBC = { .pShaderBytecode = nullptr, .BytecodeLength = 0 };

		// レンダーターゲットのブレンド
		const std::vector RTBDs = {
			D3D12_RENDER_TARGET_BLEND_DESC({
				.BlendEnable = FALSE, .LogicOpEnable = FALSE,
				.SrcBlend = D3D12_BLEND_ONE, .DestBlend = D3D12_BLEND_ZERO, .BlendOp = D3D12_BLEND_OP_ADD,
				.SrcBlendAlpha = D3D12_BLEND_ONE, .DestBlendAlpha = D3D12_BLEND_ZERO, .BlendOpAlpha = D3D12_BLEND_OP_ADD,
				.LogicOp = D3D12_LOGIC_OP_NOOP,
				.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL,
			}),
		};

		// ラスタライザステート
		constexpr D3D12_RASTERIZER_DESC RD = {
			.FillMode = D3D12_FILL_MODE_SOLID,
			.CullMode = D3D12_CULL_MODE_BACK, .FrontCounterClockwise = TRUE,
			.DepthBias = D3D12_DEFAULT_DEPTH_BIAS, .DepthBiasClamp = D3D12_DEFAULT_DEPTH_BIAS_CLAMP, .SlopeScaledDepthBias = D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS,
			.DepthClipEnable = TRUE,
			.MultisampleEnable = FALSE, .AntialiasedLineEnable = FALSE, .ForcedSampleCount = 0,
			.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF
		};

		// デプスステンシルステート
		constexpr D3D12_DEPTH_STENCILOP_DESC DSOD = {
			.StencilFailOp = D3D12_STENCIL_OP_KEEP,
			.StencilDepthFailOp = D3D12_STENCIL_OP_KEEP,
			.StencilPassOp = D3D12_STENCIL_OP_KEEP,
			.StencilFunc = D3D12_COMPARISON_FUNC_ALWAYS
		};
		const D3D12_DEPTH_STENCIL_DESC DSD = {
			.DepthEnable = HasDepth(), .DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL, .DepthFunc = D3D12_COMPARISON_FUNC_LESS,
			.StencilEnable = FALSE, .StencilReadMask = D3D12_DEFAULT_STENCIL_READ_MASK, .StencilWriteMask = D3D12_DEFAULT_STENCIL_WRITE_MASK,
			.FrontFace = DSOD, .BackFace = DSOD
		};

		// インプットエレメント
		const std::array IEDs = {
			D3D12_INPUT_ELEMENT_DESC({ .SemanticName = "POSITION", .SemanticIndex = 0, .Format = DXGI_FORMAT_R32G32B32_FLOAT, .InputSlot = 0, .AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT, .InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, .InstanceDataStepRate = 0 }),
			D3D12_INPUT_ELEMENT_DESC({ .SemanticName = "TEXCOORD", .SemanticIndex = 0, .Format = DXGI_FORMAT_R32G32_FLOAT, .InputSlot = 0, .AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT, .InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, .InstanceDataStepRate = 0 }),
		};

		// レンダーターゲットフォーマット
		const std::array RTVFormats = { static_cast<const DXGI_FORMAT>(XrSwapchainFormat) };

		// デプスステンシルフォーマット
		const auto DSVFormat = DSD.DepthEnable ? static_cast<const DXGI_FORMAT>(XrDepthSwapchainFormat) : DXGI_FORMAT_UNKNOWN;

		D3D12_GRAPHICS_PIPELINE_STATE_DESC GPSD = {
			.pRootSignature = RS,
			.VS = SBCs[0], .PS = SBCs[1], .DS = NullSBC, .HS = NullSBC, .GS = NullSBC,
			.StreamOutput = D3D12_STREAM_OUTPUT_DESC({
				.pSODeclaration = nullptr, .NumEntries = 0,
				.pBufferStrides = nullptr, .NumStrides = 0,
				.RasterizedStream = 0
			}),
			.BlendState = D3D12_BLEND_DESC({
				.AlphaToCoverageEnable = FALSE,
				.IndependentBlendEnable = FALSE,
				.RenderTarget = {}
			}),
			.SampleMask = D3D12_DEFAULT_SAMPLE_MASK,
			.RasterizerState = RD,
			.DepthStencilState = DSD,
			.InputLayout = D3D12_INPUT_LAYOUT_DESC({ .pInputElementDescs = std::data(IEDs), .NumElements = static_cast<const UINT>(std::size(IEDs)) }),
			.IBStripCutValue = D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_DISABLED,
			.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE,
			.NumRenderTargets = static_cast<const UINT>(std::size(RTVFormats)), .RTVFormats = {},
			.DSVFormat = DSVFormat,
			.SampleDesc = DXGI_SAMPLE_DESC({ .Count = 1, .Quality = 0 }),
			.NodeMask = 0,
			.CachedPSO = D3D12_CACHED_PIPELINE_STATE({ .pCachedBlob = nullptr, .CachedBlobSizeInBytes = 0 }),
			.Flags = D3D12_PIPELINE_STATE_FLAG_NONE
		};
		std::ranges::copy(RTBDs, GPSD.BlendState.RenderTarget);
		std::ranges::copy(RTVFormats, GPSD.RTVFormats);

		auto& PS = DxPipelineStates.emplace_back();
		DX_VERIFY(DxDevice->CreateGraphicsPipelineState(&GPSD, __uuidof(PS), PS.put_void()));
	}

	virtual void CreateDxDescriptorHeap_CbvSrvUav() override {
		// CSV, SRV デスクリプタヒープ
		const D3D12_DESCRIPTOR_HEAP_DESC Desc = {
			.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
			.NumDescriptors = static_cast<UINT>(std::size(DxConstantBuffers) + std::size(DxTextures)),
			.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
			.NodeMask = 0
		};
		auto& Heap = DxCbvSrvUavHeaps.emplace_back();
		DX_VERIFY(DxDevice->CreateDescriptorHeap(&Desc, __uuidof(Heap), Heap.put_void()));

		// CBV
		auto Handle = Heap->GetCPUDescriptorHandleForHeapStart();
		const auto IncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		for (const auto& i : DxConstantBuffers) {
			const D3D12_CONSTANT_BUFFER_VIEW_DESC CBVD = { .BufferLocation = i->GetGPUVirtualAddress(), .SizeInBytes = static_cast<const UINT>(i->GetDesc().Width), };
			DxDevice->CreateConstantBufferView(&CBVD, Handle);
			Handle.ptr += IncSize;
		}

		// ここでは初期値 nullptr で SRV を仮作成しておく (SRV はキャプチャ後に正作成する)
		const D3D12_SHADER_RESOURCE_VIEW_DESC SRVD = {
			.Format = DXGI_FORMAT_R8G8B8A8_UNORM,
			.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D,
			.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
			.Texture2D = D3D12_TEX2D_SRV({
				.MostDetailedMip = 0,
				.MipLevels = 1,
				.PlaneSlice = 0,
				.ResourceMinLODClamp = 0.0f
			})
		};
		DxDevice->CreateShaderResourceView(nullptr, &SRVD, Handle);
	}

	virtual void PopulateDxCommandList(const size_t i) override {
		const auto CA = DxCommandAllocators[0].get();
		const auto CL = DxCommandLists[i].get();
		DX_VERIFY(CL->Reset(CA, nullptr)); {
			// ルートシグネチャ
			CL->SetGraphicsRootSignature(DxRootSignatures[0].get());

			// パイプラインステート
			CL->SetPipelineState(DxPipelineStates[0].get());

			// CBV
			{
				auto& Heap = DxCbvSrvUavHeaps[0];

				const std::array DHs = { Heap.get() };
				CL->SetDescriptorHeaps(static_cast<const UINT>(std::size(DHs)), std::data(DHs));

				// CBV b0, b1
				auto GpuHandle = Heap->GetGPUDescriptorHandleForHeapStart();
				const auto IncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
				GpuHandle.ptr += IncSize * i;
				// フレーム毎 CBV b0 (ViewProj)
				CL->SetGraphicsRootDescriptorTable(0, GpuHandle);
				GpuHandle.ptr += IncSize;
				// オブジェクト毎 CBV b1 (World)
				CL->SetGraphicsRootDescriptorTable(1, GpuHandle);
				GpuHandle.ptr += IncSize;

				// SRV t0
				GpuHandle = Heap->GetGPUDescriptorHandleForHeapStart();
				GpuHandle.ptr += IncSize * std::size(DxConstantBuffers);
				CL->SetGraphicsRootDescriptorTable(2, GpuHandle);

				// ビューポート、シザー
				CL->RSSetViewports(static_cast<const UINT>(std::size(DxViewports)), std::data(DxViewports));
				CL->RSSetScissorRects(static_cast<const UINT>(std::size(DxScissorRects)), std::data(DxScissorRects));
			}

			// RTV ハンドル
			auto& RtvHeap = DxRtvHeaps[0];
			auto RtvCpuHandle = RtvHeap->GetCPUDescriptorHandleForHeapStart();
			const auto RtvIncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
			RtvCpuHandle.ptr += RtvIncSize * i;

			if (HasDepth()) {
				// DSV ハンドル
				auto& DsvHeap = DxDsvHeaps[0];
				auto DsvCpuHandle = DsvHeap->GetCPUDescriptorHandleForHeapStart();

				// レンダーターゲット (RTV, DSV)
				const std::array RTCHs = { RtvCpuHandle };
				CL->OMSetRenderTargets(static_cast<const UINT>(std::size(RTCHs)), std::data(RTCHs), FALSE, &DsvCpuHandle);

				// クリア (RTV, DSV)
				constexpr std::array<D3D12_RECT, 0> Rects = {};
				CL->ClearRenderTargetView(RtvCpuHandle, DirectX::Colors::SkyBlue, static_cast<const UINT>(std::size(Rects)), std::data(Rects));
				CL->ClearDepthStencilView(DsvCpuHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, static_cast<const UINT>(std::size(Rects)), std::data(Rects));
			}
			else {
				// レンダーターゲット (RTV)
				const std::array RTCHs = { RtvCpuHandle };
				CL->OMSetRenderTargets(static_cast<const UINT>(std::size(RTCHs)), std::data(RTCHs), FALSE, nullptr);

				// クリア (RTV)
				constexpr std::array<D3D12_RECT, 0> Rects = {};
				CL->ClearRenderTargetView(RtvCpuHandle, DirectX::Colors::SkyBlue, static_cast<const UINT>(std::size(Rects)), std::data(Rects));
			}

			// 描画コマンド発行
			{
				const std::array VBViews = { DxVertexBuffers[0].second };
				CL->IASetVertexBuffers(0, static_cast<const UINT>(std::size(VBViews)), std::data(VBViews));
				CL->IASetIndexBuffer(&DxIndexBuffers[0].second);

				CL->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
				CL->ExecuteIndirect(DxIndirectBuffers[0].second.get(), 1, DxIndirectBuffers[0].first.get(), 0, nullptr, 0);
			}
		} DX_VERIFY(CL->Close());
	}

	Capture::OnCaptureCallback OnCapture = [&](winrt::com_ptr<ID3D11Texture2D> Surface) {
		if (std::empty(DxTextures)) {
			Super::Init();
		}

		auto& Tex = DxTextures[0];
		// キャプチャ初期化は初回のみ、ウインドウを選択し直したい場合には ReCreate() してください
		if (Tex != nullptr) {
			return;
		}

		// 共有ハンドルを作成
		auto DxgiRes = Surface.as<IDXGIResource1>();
		winrt::handle SharedHandle;
		DxgiRes->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, nullptr, SharedHandle.put());
		// リソースを取得
		winrt::check_hresult(DxDevice->OpenSharedHandle(SharedHandle.get(), IID_PPV_ARGS(Tex.put())));

		// (仮作成していた) SRV を正作成
		auto& Heap = DxCbvSrvUavHeaps[0];
		auto CpuHandle = Heap->GetCPUDescriptorHandleForHeapStart();
		const auto IncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		CpuHandle.ptr += IncSize * std::size(DxConstantBuffers);
		const auto Desc = Tex->GetDesc();
		const D3D12_SHADER_RESOURCE_VIEW_DESC SRVD = {
			.Format = Desc.Format,
			.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D,
			.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
			.Texture2D = D3D12_TEX2D_SRV({
				.MostDetailedMip = 0,
				.MipLevels = Desc.MipLevels,
				.PlaneSlice = 0,
				.ResourceMinLODClamp = 0.0f
			})
		};
		DxDevice->CreateShaderResourceView(Tex.get(), &SRVD, CpuHandle);
	};

	virtual void DrawXr(const uint32_t Index) override {
		Super::DrawXr(Index);
	}

	virtual void Init() override {
		Super::Init();

		Capture::PickWindowAndStart(CaptureXRDX::OnCapture);
	}
};
