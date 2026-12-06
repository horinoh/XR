#pragma once

#if defined(XR_USE_GRAPHICS_API_D3D12)
#include "..\DX.h"
#endif
#include "..\OpenXR.h"
#include "..\SRD.h"
#include "XRDX.h"

class TriangleXRDX : public XRDX
{
private:
	using Super = XRDX;
public:
	virtual void CreateDxGeometry() override {
		// 頂点バッファ
		constexpr std::array Vertices = {
			DirectX::XMFLOAT3({ 0.0f, 0.5f, 0.0f }),
			DirectX::XMFLOAT3({ -0.5f, -0.5f, 0.0f }),
			DirectX::XMFLOAT3({ 0.5f, -0.5f, 0.0f }),
		};
		auto& VB = DxVertexBuffers.emplace_back();
		DX::CreateDxDefaultResource(VB.first.put(), static_cast<const UINT>(sizeof(Vertices)));
		VB.second = D3D12_VERTEX_BUFFER_VIEW({ .BufferLocation = VB.first->GetGPUVirtualAddress(), .SizeInBytes = static_cast<const UINT>(sizeof(Vertices)), .StrideInBytes = sizeof(Vertices[0]) });

		winrt::com_ptr<ID3D12Resource> UploadResVertex;
		DX::CreateDxUploadResource(UploadResVertex.put(), static_cast<const UINT>(sizeof(Vertices)), std::data(Vertices));

		// インデックスバッファ
		constexpr std::array Indices = { UINT32(0), UINT32(1), UINT32(2) };
		auto& IB = DxIndexBuffers.emplace_back();
		DX::CreateDxDefaultResource(IB.first.put(), static_cast<const UINT>(sizeof(Indices)));
		IB.second = D3D12_INDEX_BUFFER_VIEW({ .BufferLocation = IB.first->GetGPUVirtualAddress(), .SizeInBytes = static_cast<const UINT>(sizeof(Indices)), .Format = DXGI_FORMAT_R32_UINT });

		winrt::com_ptr<ID3D12Resource> UploadResIndex;
		DX::CreateDxUploadResource(UploadResIndex.put(), static_cast<const UINT>(sizeof(Indices)), std::data(Indices));

		// インダイレクトバッファ
		constexpr D3D12_DRAW_INDEXED_ARGUMENTS DIA = {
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

		winrt::com_ptr<ID3D12Resource> UploadResIndirect;
		DX::CreateDxUploadResource(UploadResIndirect.put(), static_cast<const UINT>(sizeof(DIA)), &DIA);

		// コピーコマンドを発行
		{
			const auto CA = DxCommandAllocators[0].get();
			const auto CL = DxCommandLists[0].get();
			DX_VERIFY(CL->Reset(CA, nullptr)); {
				auto& ResVertex = DxVertexBuffers[0].first;
				CL->CopyBufferRegion(ResVertex.get(), 0, UploadResVertex.get(), 0, static_cast<const UINT64>(sizeof(Vertices)));

				auto& ResIndex = DxIndexBuffers[0].first;
				CL->CopyBufferRegion(ResIndex.get(), 0, UploadResIndex.get(), 0, static_cast<const UINT64>(sizeof(Indices)));

				auto& ResIndirect = DxIndirectBuffers[0].first;
				CL->CopyBufferRegion(ResIndirect.get(), 0, UploadResIndirect.get(), 0, static_cast<const UINT64>(sizeof(DIA)));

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
		}
	}

	virtual void CreateDxConstantBuffer() override {
		// フレーム毎 b0 (ViewProjection)
		const std::array ViewProjs = { DirectX::XMMatrixIdentity(), DirectX::XMMatrixIdentity() }; // 左右分
		DX::CreateDxUploadResource(DxConstantBuffers.emplace_back().put(), static_cast<const UINT>(RoundUp256(sizeof(ViewProjs))), std::data(ViewProjs));

		// オブジェクト毎 b1 (World)
		const std::array World = { DirectX::XMMatrixIdentity() };
		DX::CreateDxUploadResource(DxConstantBuffers.emplace_back().put(), static_cast<const UINT>(RoundUp256(sizeof(World))), std::data(World));
	}

	virtual void CreateDxRootSignature() override {
		// ルートシグネチャバージョンをチェック
		D3D12_FEATURE_DATA_ROOT_SIGNATURE FDRS = { .HighestVersion = D3D_ROOT_SIGNATURE_VERSION_1_2 };
		DX_VERIFY(DxDevice->CheckFeatureSupport(D3D12_FEATURE_ROOT_SIGNATURE, reinterpret_cast<void*>(&FDRS), sizeof(FDRS)));
		assert(D3D_ROOT_SIGNATURE_VERSION_1_2 == FDRS.HighestVersion && "");

		// ルートパラメータ (頂点シェーダ CBV b0, b1)
		constexpr std::array PerFrame_CBVs = {
			D3D12_DESCRIPTOR_RANGE1({
				.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV,
				.NumDescriptors = 1, .BaseShaderRegister = 0, .RegisterSpace = 0,
				.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE,
				.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND
			}),
		};
		constexpr std::array PerObject_CBVs = {
			D3D12_DESCRIPTOR_RANGE1({
				.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV,
				.NumDescriptors = 1, .BaseShaderRegister = 1, .RegisterSpace = 0,
				.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE,
				.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND
			}),
		};
		const std::array RPs = {
			// フレーム毎 b0 (ViewProjection)
			D3D12_ROOT_PARAMETER1({
				.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
				.DescriptorTable = D3D12_ROOT_DESCRIPTOR_TABLE1({ .NumDescriptorRanges = std::size(PerFrame_CBVs), .pDescriptorRanges = std::data(PerFrame_CBVs) }),
				.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX
			}),
				// オブジェクト毎 b1 (World)
				D3D12_ROOT_PARAMETER1({
					.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
					.DescriptorTable = D3D12_ROOT_DESCRIPTOR_TABLE1({ .NumDescriptorRanges = std::size(PerObject_CBVs), .pDescriptorRanges = std::data(PerObject_CBVs) }),
					.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX
				}),
		};

		// スタティックサンプラ
		constexpr std::array<D3D12_STATIC_SAMPLER_DESC1, 0> SSDs = {};

		// シリアライズ (入力インプット、シェーダアクセスの指定)
		const D3D12_ROOT_SIGNATURE_DESC2 RSD = {
			.NumParameters = static_cast<const UINT>(std::size(RPs)), .pParameters = std::data(RPs),
			.NumStaticSamplers = static_cast<const UINT>(std::size(SSDs)), .pStaticSamplers = std::data(SSDs),
			.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT |
			D3D12_ROOT_SIGNATURE_FLAG_DENY_HULL_SHADER_ROOT_ACCESS |
			D3D12_ROOT_SIGNATURE_FLAG_DENY_DOMAIN_SHADER_ROOT_ACCESS |
			D3D12_ROOT_SIGNATURE_FLAG_DENY_GEOMETRY_SHADER_ROOT_ACCESS |
			D3D12_ROOT_SIGNATURE_FLAG_DENY_PIXEL_SHADER_ROOT_ACCESS |
			D3D12_ROOT_SIGNATURE_FLAG_DENY_AMPLIFICATION_SHADER_ROOT_ACCESS |
			D3D12_ROOT_SIGNATURE_FLAG_DENY_MESH_SHADER_ROOT_ACCESS,
		};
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
		DX_VERIFY(D3DReadFileToBlob(std::data((std::filesystem::path(".") / "VertexShader.cso").wstring()), Blobs.emplace_back().put()));
		DX_VERIFY(D3DReadFileToBlob(std::data((std::filesystem::path(".") / "PixelShader.cso").wstring()), Blobs.emplace_back().put()));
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
		const std::vector IEDs = {
			// 頂点毎 (Per Vertex)
			D3D12_INPUT_ELEMENT_DESC({ .SemanticName = "POSITION", .SemanticIndex = 0, .Format = DXGI_FORMAT_R32G32B32_FLOAT, .InputSlot = 0, .AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT, .InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, .InstanceDataStepRate = 0 }),
			//D3D12_INPUT_ELEMENT_DESC({ .SemanticName = "NORMAL", .SemanticIndex = 0, .Format = DXGI_FORMAT_R32G32B32_FLOAT, .InputSlot = 0, .AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT, .InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, .InstanceDataStepRate = 0 }),
			//D3D12_INPUT_ELEMENT_DESC({ .SemanticName = "TEXCOORD", .SemanticIndex = 0, .Format = DXGI_FORMAT_R32G32_FLOAT, .InputSlot = 0, .AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT, .InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, .InstanceDataStepRate = 0 }),
			//D3D12_INPUT_ELEMENT_DESC({ .SemanticName = "COLOR", .SemanticIndex = 0, .Format = DXGI_FORMAT_R32G32B32A32_FLOAT, .InputSlot = 0, .AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT, .InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, .InstanceDataStepRate = 0 }),

			//!< インスタンス毎 (Per Instance)
			//D3D12_INPUT_ELEMENT_DESC({ .SemanticName = "", .SemanticIndex = 0, .Format = DXGI_FORMAT_R32G32_FLOAT, .InputSlot = 1, .AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT, .InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, .InstanceDataStepRate = 1 }),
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
				.AlphaToCoverageEnable = TRUE,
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
	
	virtual void CreateDxDescriptorHeap() override {
		Super::CreateDxDescriptorHeap();

		// CSV デスクリプタヒープ
		const D3D12_DESCRIPTOR_HEAP_DESC CbvDesc = {
			.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
			.NumDescriptors = static_cast<UINT>(std::size(DxConstantBuffers)),
			.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
			.NodeMask = 0
		};
		auto& CbvHeap = DxCbvSrvUavHeaps.emplace_back();
		DX_VERIFY(DxDevice->CreateDescriptorHeap(&CbvDesc, __uuidof(CbvHeap), CbvHeap.put_void()));

		auto CbvHandle = CbvHeap->GetCPUDescriptorHandleForHeapStart();
		const auto CbvIncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		for (const auto& i : DxConstantBuffers) {
			const D3D12_CONSTANT_BUFFER_VIEW_DESC CBVD = { .BufferLocation = i->GetGPUVirtualAddress(), .SizeInBytes = static_cast<const UINT>(i->GetDesc().Width), };
			DxDevice->CreateConstantBufferView(&CBVD, CbvHandle);
			CbvHandle.ptr += CbvIncSize;
		}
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
				auto& CbvHeap = DxCbvSrvUavHeaps[0];

				const std::array DHs = { CbvHeap.get() };
				CL->SetDescriptorHeaps(static_cast<const UINT>(std::size(DHs)), std::data(DHs));

				auto CbvHandle = CbvHeap->GetGPUDescriptorHandleForHeapStart();
				const auto CbvIncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
				// フレーム毎 CBV b0 (ViewProjection)
				CL->SetGraphicsRootDescriptorTable(0, CbvHandle);
				// オブジェクト毎 CBV b1 (World)
				CbvHandle.ptr += CbvIncSize;
				CL->SetGraphicsRootDescriptorTable(1, CbvHandle);

				// ビューポート、シザー
				CL->RSSetViewports(static_cast<const UINT>(std::size(DxViewports)), std::data(DxViewports));
				CL->RSSetScissorRects(static_cast<const UINT>(std::size(DxScissorRects)), std::data(DxScissorRects));
			}

			// RTV ハンドル
			auto& RtvHeap = DxRtvHeaps[0];
			auto RtvHandle = RtvHeap->GetCPUDescriptorHandleForHeapStart();
			const auto RtvIncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
			RtvHandle.ptr += RtvIncSize * i;

			if (HasDepth()) {
				// DSV ハンドル
				auto& DsvHeap = DxDsvHeaps[0];
				auto DsvHandle = DsvHeap->GetCPUDescriptorHandleForHeapStart();

				// レンダーターゲット (RTV, DSV)
				const std::array RTCHs = { RtvHandle };
				CL->OMSetRenderTargets(static_cast<const UINT>(std::size(RTCHs)), std::data(RTCHs), FALSE, &DsvHandle);

				// クリア (RTV, DSV)
				constexpr std::array<D3D12_RECT, 0> Rects = {};
				CL->ClearRenderTargetView(RtvHandle, DirectX::Colors::SkyBlue, static_cast<const UINT>(std::size(Rects)), std::data(Rects));
				CL->ClearDepthStencilView(DsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, static_cast<const UINT>(std::size(Rects)), std::data(Rects));
			}
			else {
				// レンダーターゲット (RTV)
				const std::array RTCHs = { RtvHandle };
				CL->OMSetRenderTargets(static_cast<const UINT>(std::size(RTCHs)), std::data(RTCHs), FALSE, nullptr);

				// クリア (RTV)
				constexpr std::array<D3D12_RECT, 0> Rects = {};
				CL->ClearRenderTargetView(RtvHandle, DirectX::Colors::SkyBlue, static_cast<const UINT>(std::size(Rects)), std::data(Rects));
			}

			// 描画
			{
				const std::array VBViews = { DxVertexBuffers[0].second };
				CL->IASetVertexBuffers(0, static_cast<const UINT>(std::size(VBViews)), std::data(VBViews));
				CL->IASetIndexBuffer(&DxIndexBuffers[0].second);

				CL->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
				
				CL->ExecuteIndirect(DxIndirectBuffers[0].second.get(), 1, DxIndirectBuffers[0].first.get(), 0, nullptr, 0);
			}
		} DX_VERIFY(CL->Close());
	}

	virtual void Init() override {
		OpenXR::CreateXrInstance();

		DX::CreateDxDevice();
		DX::CreateDxCommandQueue();

		DX::CreateDxFence();

#if defined(XR_USE_GRAPHICS_API_D3D12)
		OpenXR::CreateSession(DX::DxDevice.get(), DX::DxCommandQueue.get());
#endif
		SRD::EnumerateSrdDevice();

		OpenXR::CreateXrReferenceSpace();
		OpenXR::CreateXrViews();

		OpenXR::CreateXrSwapchain(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_D32_FLOAT);
		OpenXR::GetXrSwapchainImage();

		CreateDxCommandList();

		CreateDxGeometry();

		CreateDxConstantBuffer();

		CreateDxRootSignature();
		
		CreateDxPipelineState();

		CreateDxDescriptorHeap();

		CreateDxTargetView();

		CreateDxViewport();

		for (auto i = 0; i < std::size(DxCommandLists); ++i) {
			PopulateDxCommandList(i);
		}

		OpenXR::BeginXrSession();
	}

	virtual void DrawXr(const uint32_t Index) override
	{
		// 左右のプロジェクション、ビューマトリクスを求める
		//constexpr auto NearZ = 0.01f;
		//constexpr auto FarZ = 100.0f;
		//const auto& Left = XrViews[0];
		//{
		//	const auto TanL = std::tanf(Left.fov.angleLeft);
		//	const auto TanR = std::tanf(Left.fov.angleRight);
		//	const auto TanD = std::tanf(Left.fov.angleDown);
		//	const auto TanU = std::tanf(Left.fov.angleUp);
		//	const auto FovX = TanR - TanL;
		//	const auto FovY = TanU - TanD;

		//	const auto Aspect = FovX / FovY;
		//	const auto ProjectionL = DirectX::XMMatrixPerspectiveFovLH(FovY, Aspect, NearZ, FarZ);

		//	const auto& Ori = Left.pose.orientation;
		//	const auto Quat = DirectX::XMFLOAT4(Ori.x, Ori.y, Ori.z, Ori.w);
		//	const auto R = DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&Quat));
		//	const auto& Pos = Left.pose.position;
		//	const auto T = DirectX::XMMatrixTranslation(Pos.x, Pos.y, Pos.z);
		//	const auto ViewL = DirectX::XMMatrixInverse(nullptr, DirectX::XMMatrixMultiply(T, R));
		//}
		//const auto& Right = XrViews[1];
		//{
		//	const auto TanL = std::tanf(Right.fov.angleLeft);
		//	const auto TanR = std::tanf(Right.fov.angleRight);
		//	const auto TanD = std::tanf(Right.fov.angleDown);
		//	const auto TanU = std::tanf(Right.fov.angleUp);
		//	const auto FovX = TanR - TanL;
		//	const auto FovY = TanU - TanD;

		//	const auto Aspect = FovX / FovY;
		//	const auto ProjectionR = DirectX::XMMatrixPerspectiveFovLH(FovY, Aspect, NearZ, FarZ);

		//	const auto& Ori = Right.pose.orientation;
		//	const auto Quat = DirectX::XMFLOAT4(Ori.x, Ori.y, Ori.z, Ori.w);
		//	const auto R = DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&Quat));
		//	const auto& Pos = Right.pose.position;
		//	const auto T = DirectX::XMMatrixTranslation(Pos.x, Pos.y, Pos.z);
		//	const auto ViewR = DirectX::XMMatrixInverse(nullptr, DirectX::XMMatrixMultiply(T, R));
		//}

		Super::DrawXr(Index);
	}
};