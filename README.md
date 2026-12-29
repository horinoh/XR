# XR

- プロジェクト右クリック - Properties - Configuration Properties - General - C++ Language Standard を ISO C++23 にする

## OpenXR
- ~~ソリューション右クリック - Manage NuGetPackages for... - Browse - OpenXR Khronos で検索してインストール~~
- [OpenXR](https://github.com/KhronosGroup/OpenXR-SDK/releases) から .nupkg をダウンロード
- Visual Studio
    - Tool - Options - NuGet Package Manager - Source - +Add で .nupkg をダウンロードしたフォルダを追加
    - ソリューション右クリック - Manage NuGetPackages for... - Package source に上記で追加したフォルダを選択してインストールする

## SRD
- サンプルをダウンロードし common/ srd-api/ srd-openxr/ xr-runtime/ フォルダの中身をコピーする
- Visual Studio
    - それぞれのフォルダ内の include/ を プロパティ - C++ - 追加のインクルードディレクトリへ指定する
    - それぞれのフォルダ内の src/*.cpp を Sources/ へドラッグアンドドロップして追加

### DX
- プリプロセッサ XR_USE_GRAPHICS_API_D3D12 を定義

## テクスチャ
- ソリューション右クリック - Manage NuGetPackages for... - directxtk12_desktop_win10 をインストール

### DML
- ソリューション右クリック - Manage NuGetPackages for... - 
Microsoft.ML.OnnxRuntime.DirectML をインストール
- プロジェクト右クリック - Properties - DirectML NuGet - Disable Debug Layer Copy を Debug では No、Release では Yes にしておく
- depth_anything_v2_vits.onnx は [ここ](https://github.com/fabio-sim/Depth-Anything-ONNX/releases) からダウンロードして配置しておく

# 素材
- https://ambientcg.com/