#pragma once

#include "Resource.h"

#if defined(XR_USE_GRAPHICS_API_D3D12)
#include "..\DX.h"
#endif
#include "..\OpenXR.h"
#include "..\SRD.h"
#include "..\XRDX.h"

#include "..\DML.h"

class DepthXRDX : public XRDX, public DML
{
private:
	using Super = XRDX;

protected:
	struct PreProcess
	{
		uint32_t Width;
		uint32_t Height;
	};
	PreProcess Pre;
	struct PostProcess : PreProcess
	{
		float MinVal;
		float MaxVal;
		uint32_t InvertDepth;
		uint32_t Normalize;
	};
	PostProcess Post;
	struct ConstantBuffer_Compute
	{
		ID3D12Resource* Pre = nullptr;
		ID3D12Resource* Post = nullptr;
	};
	ConstantBuffer_Compute ConstantBuffer_Compute;

public:
	virtual void CreateDxCommandQueue() override {
		Super::CreateDxCommandQueue();

		// [1] コンピュート用のコマンドキューを作成
		DX::CreateDxCommandQueue(D3D12_COMMAND_LIST_TYPE_COMPUTE);
	}
	virtual void CreateDxCommandList() override {
		Super::CreateDxCommandList();

		// コンピュート用のコマンドリスト
		CreateDxCommandListType(D3D12_COMMAND_LIST_TYPE_COMPUTE, 1);
	}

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

		// [0] インダイレクトバッファ (グラフィックス)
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

		// [1] インダイレクトバッファ (コンピュート)
		const auto DA = D3D12_DISPATCH_ARGUMENTS({
			.ThreadGroupCountX = (Pre.Width + 7) / 8,
			.ThreadGroupCountY = (Pre.Height + 7) / 8,
			.ThreadGroupCountZ = 1
			});
		auto& ID_Comp = DxIndirectBuffers.emplace_back();
		DX::CreateDxDefaultResource(ID_Comp.first.put(), static_cast<const UINT>(sizeof(DA)));
		constexpr std::array IADs_Comp = { D3D12_INDIRECT_ARGUMENT_DESC({ .Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH }), };
		const D3D12_COMMAND_SIGNATURE_DESC CSD1 = {
			.ByteStride = static_cast<const UINT>(sizeof(DA)),
			.NumArgumentDescs = static_cast<const UINT>(std::size(IADs_Comp)), .pArgumentDescs = std::data(IADs_Comp),
			.NodeMask = 0
		};
		auto& CS_Comp = ID_Comp.second;
		DX_VERIFY(DxDevice->CreateCommandSignature(&CSD1, nullptr, __uuidof(CS_Comp), CS_Comp.put_void()));

		winrt::com_ptr<ID3D12Resource> UploadDispatch;
		DX::CreateDxUploadResource(UploadDispatch.put(), static_cast<const UINT>(sizeof(DA)), &DA);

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

				auto& ResDispatch = DxIndirectBuffers[1].first;
				CL->CopyBufferRegion(ResDispatch.get(), 0, UploadDispatch.get(), 0, static_cast<const UINT64>(sizeof(DA)));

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
					D3D12_RESOURCE_BARRIER({
						.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
						.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE,
						.Transition = D3D12_RESOURCE_TRANSITION_BARRIER({
							.pResource = ResDispatch.get(),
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

	virtual void CreateDxConstantBuffer() override {
		// [0, GetXrSwapchainImageCount * 2]
		Super::CreateDxConstantBuffer();

		// [GetXrSwapchainImageCount * 2]
		DX::CreateDxUploadResource(DxConstantBuffers.emplace_back().put(), static_cast<const UINT>(RoundUp256(sizeof(Pre))), &Pre);
		ConstantBuffer_Compute.Pre = DxConstantBuffers.back().get();

		// [GetXrSwapchainImageCount * 2 + 1]
		DX::CreateDxUploadResource(DxConstantBuffers.emplace_back().put(), static_cast<const UINT>(RoundUp256(sizeof(Post))), &Post);
		ConstantBuffer_Compute.Post = DxConstantBuffers.back().get();
	}

	virtual void CreateDxTexture() override {
		const auto BasePath = std::filesystem::path("..") / "DDS";

		// [0] カラーテクスチャ
		DirectX::ResourceUploadBatch Upload(DxDevice.get());
		Upload.Begin();
		{
			DX_VERIFY(CreateDDSTextureFromFile(DxDevice.get(), Upload, std::data((BasePath / "Rocks007_2K_Color.dds").wstring()), DxTextures.emplace_back().put()));
		}
		auto Finish = Upload.End(DxCommandQueues[0].get());

		// 深度テクスチャ TODO
		//DxTextures.emplace_back();

		// [0, 1] サンプラ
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
		DxStaticSamplerDescs.emplace_back(D3D12_STATIC_SAMPLER_DESC1({
			.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR,
			.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP, .AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP, .AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
			.MipLODBias = 0.0f,
			.MaxAnisotropy = 0,
			.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER,
			.BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE,
			.MinLOD = 0.0f, .MaxLOD = 1.0f,
			.ShaderRegister = 0, .RegisterSpace = 0, .ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL,
			.Flags = D3D12_SAMPLER_FLAG_NONE
			}));

		Finish.wait();
	}
	virtual void CreateDxUnorderedAccessBuffer() override {
		// [0]
		DX::CreateDxUnorderdAccessResource(DxUnorderedAccessBuffers.emplace_back().put(), 3 * Pre.Width * Pre.Height * sizeof(float));

		// [1]
		DX::CreateDxUnorderdAccessResource(DxUnorderedAccessBuffers.emplace_back().put(), Post.Width * Post.Height * sizeof(float));
	}

	virtual void CreateDxRootSignature() override {
		// [0]
		CreateDxRootSignature_Graphics();
		// [1]
		CreateDxRootSignature_Compute();
	}
	void CreateDxRootSignature_Graphics() {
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
				.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE,
				.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND
			}),
		};
		const std::array RPs = {
			// CBV b0 (ViewProj)
			D3D12_ROOT_PARAMETER1({
				.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
				.DescriptorTable = D3D12_ROOT_DESCRIPTOR_TABLE1({ .NumDescriptorRanges = std::size(PerFrame_CBVs), .pDescriptorRanges = std::data(PerFrame_CBVs) }),
				.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX
			}),
				// CBV b1 (World)
				D3D12_ROOT_PARAMETER1({
					.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
					.DescriptorTable = D3D12_ROOT_DESCRIPTOR_TABLE1({ .NumDescriptorRanges = std::size(PerObject_CBVs), .pDescriptorRanges = std::data(PerObject_CBVs) }),
					.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX
				}),
				// SRV t0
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

		// [0] ルートシグネチャ (グラフィックス)
		auto& RS = DxRootSignatures.emplace_back();
		DX_VERIFY(DxDevice->CreateRootSignature(0, Blob->GetBufferPointer(), Blob->GetBufferSize(), __uuidof(RS), RS.put_void()));
	}
	void CreateDxRootSignature_Compute() {
		// CBV b0
		constexpr std::array CBVs = {
			D3D12_DESCRIPTOR_RANGE1({
				.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV,
				.NumDescriptors = 1, .BaseShaderRegister = 0, .RegisterSpace = 0,
				.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE,
				.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND
			}),
		};
		// SRV t0
		constexpr std::array SRVs = {
			D3D12_DESCRIPTOR_RANGE1({
				.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV,
				.NumDescriptors = 1, .BaseShaderRegister = 0, .RegisterSpace = 0,
				.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE,
				.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND
			}),
		};
		// UAV u0
		constexpr std::array UAVs = {
			D3D12_DESCRIPTOR_RANGE1({
				.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV,
				.NumDescriptors = 1, .BaseShaderRegister = 0, .RegisterSpace = 0,
				.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE,
				.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND
			}),
		};
		const std::array RPs = {
			// CBV b0
			D3D12_ROOT_PARAMETER1({
				.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
				.DescriptorTable = D3D12_ROOT_DESCRIPTOR_TABLE1({ .NumDescriptorRanges = std::size(CBVs), .pDescriptorRanges = std::data(CBVs) }),
				.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL
			}),
				// SRV t0
				D3D12_ROOT_PARAMETER1({
					.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
					.DescriptorTable = D3D12_ROOT_DESCRIPTOR_TABLE1({ .NumDescriptorRanges = std::size(SRVs), .pDescriptorRanges = std::data(SRVs) }),
					.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL
				}),
				// UAV u0
				D3D12_ROOT_PARAMETER1({
					.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
					.DescriptorTable = D3D12_ROOT_DESCRIPTOR_TABLE1({ .NumDescriptorRanges = std::size(UAVs), .pDescriptorRanges = std::data(UAVs) }),
					.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL
				}),
		};

		const std::array SSDs = { DxStaticSamplerDescs[1] };

		const D3D12_ROOT_SIGNATURE_DESC2 RSD = {
			.NumParameters = static_cast<const UINT>(std::size(RPs)), .pParameters = std::data(RPs),
			.NumStaticSamplers = static_cast<const UINT>(std::size(SSDs)), .pStaticSamplers = std::data(SSDs),
			.Flags =
				D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT |
				D3D12_ROOT_SIGNATURE_FLAG_DENY_VERTEX_SHADER_ROOT_ACCESS |
				D3D12_ROOT_SIGNATURE_FLAG_DENY_DOMAIN_SHADER_ROOT_ACCESS |
				D3D12_ROOT_SIGNATURE_FLAG_DENY_HULL_SHADER_ROOT_ACCESS |
				D3D12_ROOT_SIGNATURE_FLAG_DENY_GEOMETRY_SHADER_ROOT_ACCESS |
				D3D12_ROOT_SIGNATURE_FLAG_DENY_PIXEL_SHADER_ROOT_ACCESS |
				D3D12_ROOT_SIGNATURE_FLAG_DENY_AMPLIFICATION_SHADER_ROOT_ACCESS |
				D3D12_ROOT_SIGNATURE_FLAG_DENY_MESH_SHADER_ROOT_ACCESS,
		};
		D3D12_FEATURE_DATA_ROOT_SIGNATURE FDRS = { .HighestVersion = D3D_ROOT_SIGNATURE_VERSION_1_2 };
		DX_VERIFY(DxDevice->CheckFeatureSupport(D3D12_FEATURE_ROOT_SIGNATURE, reinterpret_cast<void*>(&FDRS), sizeof(FDRS)));
		const D3D12_VERSIONED_ROOT_SIGNATURE_DESC VRSD = { .Version = FDRS.HighestVersion, .Desc_1_2 = RSD, };
		winrt::com_ptr<ID3DBlob> Blob;
		winrt::com_ptr<ID3DBlob> ErrorBlob;
		DX_VERIFY(D3D12SerializeVersionedRootSignature(&VRSD, Blob.put(), ErrorBlob.put()));

		// [1] ルートシグネチャ (コンピュート)
		auto& RS = DxRootSignatures.emplace_back();
		DX_VERIFY(DxDevice->CreateRootSignature(0, Blob->GetBufferPointer(), Blob->GetBufferSize(), __uuidof(RS), RS.put_void()));
	}

	virtual void CreateDxPipelineState() override {
		// [0]
		CreateDxPipelineState_Graphics();
		// [1]
		CreateDxPipelineState_Compute();
	}
	void CreateDxPipelineState_Graphics() {
		// [0] ルートシグネチャ
		const auto RS = DxRootSignatures[0].get();

		// シェーダー
		std::vector<winrt::com_ptr<ID3DBlob>> Blobs;
		DX_VERIFY(D3DReadFileToBlob(std::data((std::filesystem::path(".") / "DepthXRDX.vs.cso").wstring()), Blobs.emplace_back().put()));
		DX_VERIFY(D3DReadFileToBlob(std::data((std::filesystem::path(".") / "DepthXRDX.ps.cso").wstring()), Blobs.emplace_back().put()));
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

		// [0] パイプラインステート (グラフィックス)
		auto& PS = DxPipelineStates.emplace_back();
		DX_VERIFY(DxDevice->CreateGraphicsPipelineState(&GPSD, __uuidof(PS), PS.put_void()));
	}
	void CreateDxPipelineState_Compute() {
		// [1] ルートシグネチャ
		const auto RS = DxRootSignatures[1].get();

		// 前処理
		{
			winrt::com_ptr<ID3DBlob> Blob;
			DX_VERIFY(D3DReadFileToBlob(std::data((std::filesystem::path(".") / "Depth_PRE_XRDX.cs.cso").wstring()), Blob.put()));
			const D3D12_COMPUTE_PIPELINE_STATE_DESC CPSD = {
				.pRootSignature = RS,
				.CS = D3D12_SHADER_BYTECODE({ .pShaderBytecode = Blob->GetBufferPointer(), .BytecodeLength = Blob->GetBufferSize() }),
				.NodeMask = 0,
				.CachedPSO = D3D12_CACHED_PIPELINE_STATE({ .pCachedBlob = nullptr, .CachedBlobSizeInBytes = 0 }),
				.Flags = D3D12_PIPELINE_STATE_FLAG_NONE
			};

			// [1] パイプラインステート (コンピュート)
			auto& PS = DxPipelineStates.emplace_back();
			DX_VERIFY(DxDevice->CreateComputePipelineState(&CPSD, __uuidof(PS), PS.put_void()));
		}
		// 後処理
		{
			winrt::com_ptr<ID3DBlob> Blob;
			DX_VERIFY(D3DReadFileToBlob(std::data((std::filesystem::path(".") / "Depth_POST_XRDX.cs.cso").wstring()), Blob.put()));
			const D3D12_COMPUTE_PIPELINE_STATE_DESC CPSD = {
				.pRootSignature = RS,
				.CS = D3D12_SHADER_BYTECODE({ .pShaderBytecode = Blob->GetBufferPointer(), .BytecodeLength = Blob->GetBufferSize() }),
				.NodeMask = 0,
				.CachedPSO = D3D12_CACHED_PIPELINE_STATE({ .pCachedBlob = nullptr, .CachedBlobSizeInBytes = 0 }),
				.Flags = D3D12_PIPELINE_STATE_FLAG_NONE
			};

			// [2] パイプラインステート (コンピュート)
			auto& PS = DxPipelineStates.emplace_back();
			DX_VERIFY(DxDevice->CreateComputePipelineState(&CPSD, __uuidof(PS), PS.put_void()));
		}
	}

	virtual void CreateDxDescriptorHeap_CbvSrvUav() override {
		// デスクリプタヒープ
		const D3D12_DESCRIPTOR_HEAP_DESC Desc = {
			.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
			.NumDescriptors = static_cast<UINT>(std::size(DxConstantBuffers) + std::size(DxTextures) + std::size(DxUnorderedAccessBuffers)),
			.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
			.NodeMask = 0
		};
		auto& Heap = DxCbvSrvUavHeaps.emplace_back();
		DX_VERIFY(DxDevice->CreateDescriptorHeap(&Desc, __uuidof(Heap), Heap.put_void()));

		// ビュー
		auto CpuHandle = Heap->GetCPUDescriptorHandleForHeapStart();
		const auto IncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		// CBV
		for (const auto& i : DxConstantBuffers) {
			const auto CBVD = D3D12_CONSTANT_BUFFER_VIEW_DESC({
				.BufferLocation = i->GetGPUVirtualAddress(),
				.SizeInBytes = static_cast<const UINT>(i->GetDesc().Width),
				});
			DxDevice->CreateConstantBufferView(&CBVD, CpuHandle);
			CpuHandle.ptr += IncSize;
		}
		// SRV
		for (const auto& i : DxTextures) {
			// DXTK のヘルパ関数
			DirectX::CreateShaderResourceView(DxDevice.get(), i.get(), CpuHandle);
			CpuHandle.ptr += IncSize;
		}
		// UAV
		for (const auto& i : DxUnorderedAccessBuffers) {
			const auto UAVD = D3D12_UNORDERED_ACCESS_VIEW_DESC({
				.Format = DXGI_FORMAT_UNKNOWN,
				.ViewDimension = D3D12_UAV_DIMENSION_BUFFER,
				.Buffer = D3D12_BUFFER_UAV({
					.FirstElement = 0,
					.NumElements = 1,
					.StructureByteStride = static_cast<const UINT>(i->GetDesc().Width),
					.CounterOffsetInBytes = 0,
					.Flags = D3D12_BUFFER_UAV_FLAG_NONE,
				}),
				});
			DxDevice->CreateUnorderedAccessView(i.get(), nullptr, &UAVD, CpuHandle);
			CpuHandle.ptr += IncSize;
		}
	}

	virtual void PopulateDxCommandList(const size_t i) override {
		const auto CA = DxCommandAllocators[0].get();
		const auto CL = DxCommandLists[i].get();
		DX_VERIFY(CL->Reset(CA, nullptr)); {
			// [0] ルートシグネチャ
			CL->SetGraphicsRootSignature(DxRootSignatures[0].get());

			// [0] パイプラインステート
			CL->SetPipelineState(DxPipelineStates[0].get());

			// CBV
			{
				auto& Heap = DxCbvSrvUavHeaps[0];

				const std::array DHs = { Heap.get() };
				CL->SetDescriptorHeaps(static_cast<const UINT>(std::size(DHs)), std::data(DHs));

				auto GpuHandle = Heap->GetGPUDescriptorHandleForHeapStart();
				const auto IncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
				GpuHandle.ptr += IncSize * i;
				// CBV b0 (ViewProj)
				CL->SetGraphicsRootDescriptorTable(0, GpuHandle);
				GpuHandle.ptr += IncSize;
				// CBV b1 (World)
				CL->SetGraphicsRootDescriptorTable(1, GpuHandle);
				GpuHandle.ptr += IncSize;

				// SRV t0
				GpuHandle = Heap->GetGPUDescriptorHandleForHeapStart();
				GpuHandle.ptr += IncSize * std::size(DxConstantBuffers);
				CL->SetGraphicsRootDescriptorTable(2, GpuHandle);
				GpuHandle.ptr += IncSize;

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

	virtual void Init() override {
		CreateXrInstance();

		CreateDxDevice();
		CreateDxCommandQueue();

		auto OrtSession = DML::Init(DxDevice, DxCommandQueues[1].get(), L"depth_anything_v2_vits.onnx");
		{
			Pre.Width = static_cast<const uint32_t>(DmlInputShape[2]);
			Pre.Height = static_cast<const uint32_t>(DmlInputShape[3]);
			Post.Width = static_cast<const uint32_t>(DmlOutputShape[1]);
			Post.Height = static_cast<const uint32_t>(DmlOutputShape[2]);
		}

		CreateDxFence();

#if defined(XR_USE_GRAPHICS_API_D3D12)
		CreateXrSession(DX::DxDevice.get(), DX::DxCommandQueues[0].get());
#endif
		EnumerateSrdDevice();
		EnumerateSrdPanelSpecs();

		CreateXrReferenceSpace();
		CreateXrViews();

		CreateXrSwapchain(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_D32_FLOAT);
		GetXrSwapchainImage();

		CreateDxCommandList();

		CreateDxGeometry();

		CreateDxConstantBuffer();
		CreateDxTexture();
		CreateDxUnorderedAccessBuffer();

		CreateDxRootSignature();

		CreateDxPipelineState();

		CreateDxDescriptorHeap();

		CreateDxTargetView();

		CreateDxViewport();

		for (auto i = 0; i < GetXrSwapchainImageCount(); ++i) {
			PopulateDxCommandList(i);
		}

		BeginXrSession();

		{
			// 前処理
			DmlPreProcess();

			// 深度推定
			DML::Run(OrtSession, DxUnorderedAccessBuffers[0].get(), DxUnorderedAccessBuffers[1].get());

			// 後処理
			DmlPostProcess();
		}
	}
	// 深度推定前処理
	void DmlPreProcess()
	{
		const auto CA = DxCommandAllocators[1].get();
		const auto CL = DxCommandLists[GetXrSwapchainImageCount()].get();
		// [1]
		const auto RS = DxRootSignatures[1].get();
		// [1]
		const auto& IB = DxIndirectBuffers[1];

		//{
		//	BYTE* Mapped;
		//	DX_VERIFY(ConstantBuffer_Compute.Pre->Map(0, nullptr, reinterpret_cast<void**>(&Mapped))); {
		//		auto Pre = reinterpret_cast<PreProcess*>(Mapped);
		//		Pre->Width = static_cast<const uint32_t>(DmlInputShape[2]);
		//		Pre->Height = static_cast<const uint32_t>(DmlInputShape[3]);
		//	} ConstantBuffer_Compute.Pre->Unmap(0, nullptr);
		//}

		// [1]
		const auto PS = DxPipelineStates[1].get();

		DX_VERIFY(CL->Reset(CA, PS)); {
			CL->SetComputeRootSignature(RS);
			CL->SetPipelineState(PS);

			auto& Heap = DxCbvSrvUavHeaps[0];
			const std::array DHs = { Heap.get() };
			CL->SetDescriptorHeaps(static_cast<const UINT>(std::size(DHs)), std::data(DHs));

			const auto IncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

			// CBV b0
			auto GpuHandle = Heap->GetGPUDescriptorHandleForHeapStart();
			GpuHandle.ptr += IncSize * GetXrSwapchainImageCount() * 2; // スワップチェインイメージ数 x 2 (ViewProj + World)
			CL->SetComputeRootDescriptorTable(0, GpuHandle);

			// SRV t0
			GpuHandle = Heap->GetGPUDescriptorHandleForHeapStart();
			GpuHandle.ptr += IncSize * std::size(DxConstantBuffers);
			CL->SetComputeRootDescriptorTable(1, GpuHandle);

			// UAV u0
			GpuHandle = Heap->GetGPUDescriptorHandleForHeapStart();
			GpuHandle.ptr += IncSize * (std::size(DxConstantBuffers) + std::size(DxTextures));
			CL->SetComputeRootDescriptorTable(2, GpuHandle);

			CL->ExecuteIndirect(IB.second.get(), 1, IB.first.get(), 0, nullptr, 0);
		} DX_VERIFY(CL->Close());
	}
	// 深度推定後処理
	void DmlPostProcess()
	{
		const auto CA = DxCommandAllocators[1].get();
		const auto CL = DxCommandLists[GetXrSwapchainImageCount()].get();
		const auto RS = DxRootSignatures[1].get();
		const auto& IB = DxIndirectBuffers[1];

		//{
		//	BYTE* Mapped;
		//	DX_VERIFY(ConstantBuffer_Compute.Post->Map(0, nullptr, reinterpret_cast<void**>(&Mapped))); {
		//		auto Post = reinterpret_cast<PostProcess*>(Mapped);
		//		Post->Width = static_cast<const uint32_t>(DmlOutputShape[1]);
		//		Post->Height = static_cast<const uint32_t>(DmlOutputShape[2]);
		//		Post->MinVal = 0;
		//		Post->MaxVal = 1;
		//		Post->InvertDepth = 0;
		//		Post->Normalize = 0;
		//	} ConstantBuffer_Compute.Post->Unmap(0, nullptr);
		//}

		// [2]
		const auto PS = DxPipelineStates[2].get();

		DX_VERIFY(CL->Reset(CA, PS)); {
			CL->SetComputeRootSignature(RS);
			CL->SetPipelineState(PS);

			auto& Heap = DxCbvSrvUavHeaps[0];
			const std::array DHs = { Heap.get() };
			CL->SetDescriptorHeaps(static_cast<const UINT>(std::size(DHs)), std::data(DHs));

			const auto IncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

			// CBV b0
			auto GpuHandle = Heap->GetGPUDescriptorHandleForHeapStart();
			GpuHandle.ptr += IncSize * (GetXrSwapchainImageCount() * 2 + 1); // スワップチェインイメージ数 x 2 (ViewProj + World) + 1
			CL->SetComputeRootDescriptorTable(0, GpuHandle);

			// SRV t0
			GpuHandle = Heap->GetGPUDescriptorHandleForHeapStart();
			GpuHandle.ptr += IncSize * std::size(DxConstantBuffers)/*+ 1*/;
			CL->SetComputeRootDescriptorTable(1, GpuHandle);

			// UAV u0
			GpuHandle = Heap->GetGPUDescriptorHandleForHeapStart();
			GpuHandle.ptr += IncSize * (std::size(DxConstantBuffers) + std::size(DxTextures) + 1);
			CL->SetComputeRootDescriptorTable(2, GpuHandle);

			CL->ExecuteIndirect(IB.second.get(), 1, IB.first.get(), 0, nullptr, 0);
		} DX_VERIFY(CL->Close());
	}
};