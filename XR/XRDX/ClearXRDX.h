#pragma once

#if defined(XR_USE_GRAPHICS_API_D3D12)
#include "..\DX.h"
#endif
#include "..\OpenXR.h"
#include "..\SRD.h"
#include "..\XRDX.h"

class ClearXRDX : public XRDX
{
	virtual void PopulateDxCommandList(const size_t i) override {
		const auto CA = DxCommandAllocators[0].get();
		const auto CL = DxCommandLists[i].get();
		DX_VERIFY(CL->Reset(CA, nullptr)); {
			// ビューポート、シザー
			CL->RSSetViewports(static_cast<UINT>(std::size(DxViewports)), std::data(DxViewports));
			CL->RSSetScissorRects(static_cast<UINT>(std::size(DxScissorRects)), std::data(DxScissorRects));

			// RTV ハンドル
			auto& RtvHeap = DxRtvHeaps[0];
			auto RtvHandle = RtvHeap->GetCPUDescriptorHandleForHeapStart();
			const auto RtvIncSize = DxDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
			RtvHandle.ptr += RtvIncSize * i;

#if true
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
#else
				// レンダーターゲット (RTV)
				const std::array RTCHs = { RtvHandle };
				CL->OMSetRenderTargets(static_cast<UINT>(std::size(RTCHs)), std::data(RTCHs), FALSE, nullptr);

				// クリア (RTV)
				constexpr std::array<D3D12_RECT, 0> Rects = {};
				CL->ClearRenderTargetView(RtvHandle, DirectX::Colors::SkyBlue, static_cast<const UINT>(std::size(Rects)), std::data(Rects));
#endif
		} DX_VERIFY(CL->Close());
	}
};
