#pragma once

#include <functional>

#include <winrt/base.h>

#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <winrt/Windows.Foundation.h>

#include <windows.graphics.directx.direct3d11.interop.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.capture.h>

#include <d3d11.h>
#include <dxgi1_2.h>

#include <shobjidl_core.h>

class Capture 
{
public:
	using OnCaptureCallback = std::function<void(winrt::com_ptr<ID3D11Texture2D> Surface)>;

	Capture() {
		winrt::init_apartment(winrt::apartment_type::single_threaded);

		// d3d11 デバイス作成
		D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, Dx11Device.put(), nullptr, nullptr);
		
		// winrt デバイス作成
		auto Dxgi = Dx11Device.as<IDXGIDevice>();
		winrt::com_ptr<::IInspectable> Inspect;
		CreateDirect3D11DeviceFromDXGIDevice(Dxgi.get(), Inspect.put());
		RtDevice = Inspect.as<winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice>();
	}

	bool CpStart(winrt::Windows::Graphics::Capture::GraphicsCaptureItem CaptureItem, const OnCaptureCallback& OnCap) {
		OnCapture = OnCap;
		if (CaptureItem != nullptr) {
			const auto Size = CaptureItem.Size();

			// フレームプール作成 (別スレッド)
			FramePool = winrt::Windows::Graphics::Capture::Direct3D11CaptureFramePool::CreateFreeThreaded(RtDevice, winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized, 1, Size);
			// フレームプール作成 ()
			//FramePool = winrt::Windows::Graphics::Capture::Direct3D11CaptureFramePool::Direct3D11CaptureFramePool::Create(RtDevice, winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized, 1, Size);

			// コールバック
			Revoker = FramePool.FrameArrived(winrt::auto_revoke, { this, &Capture::OnFrameArrived });

			// キャプチャ開始
			CaptureSession = FramePool.CreateCaptureSession(CaptureItem);
			CaptureSession.StartCapture();

			return true;
		}
		return false;
	}

	winrt::fire_and_forget PickWindowAndStart(const OnCaptureCallback& OnCap) {
		HWND hWnd = GetForegroundWindow();

		winrt::Windows::Graphics::Capture::GraphicsCapturePicker Picker;

		auto Initializer = Picker.as<IInitializeWithWindow>();
		winrt::check_hresult(Initializer->Initialize(hWnd));

		auto Item = co_await Picker.PickSingleItemAsync();
		if (!Item)
		{
			co_return;
		}

		CpStart(Item, OnCap);
	}

	void CpStop() {
		Revoker.revoke();
		if (CaptureSession != nullptr) {
			CaptureSession.Close();
			CaptureSession = nullptr;
		}
		if (FramePool != nullptr) {
			FramePool.Close();
			FramePool = nullptr;
		}
		OnCapture = {};
	}

private:
	void OnFrameArrived(winrt::Windows::Graphics::Capture::Direct3D11CaptureFramePool const& Sender, winrt::Windows::Foundation::IInspectable const& Inspect) {
		const auto Frame = Sender.TryGetNextFrame();

		// サーフェスを取得
		winrt::com_ptr<ID3D11Texture2D> Surface;
		Frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>()->GetInterface(winrt::guid_of<ID3D11Texture2D>(), Surface.put_void());

		// コールバック
		OnCapture(Surface);

		// 初回キャプチャのみで良い場合
		//Stop();
	}

protected:
	winrt::com_ptr<ID3D11Device> Dx11Device;
	winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice RtDevice = nullptr;

	OnCaptureCallback OnCapture;
	winrt::Windows::Graphics::Capture::Direct3D11CaptureFramePool FramePool = nullptr;
	winrt::Windows::Graphics::Capture::GraphicsCaptureSession CaptureSession = nullptr;
	winrt::Windows::Graphics::Capture::Direct3D11CaptureFramePool::FrameArrived_revoker Revoker;
};