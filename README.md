# XR

## OpenXR
- ソリューション右クリック - Manage NuGetPackages for... - Browse - OpenXR Khronos で検索してインストール

## SRD
- サンプルをダウンロードし common/ srd-api/ srd-openxr/ xr-runtime/ フォルダの中身をコピーする
- Visual Studio
    - それぞれのフォルダ内の include/ を プロパティ - C++ - 追加のインクルードディレクトリへ指定する
    - それぞれのフォルダ内の src/*.cpp を Sources/ へドラッグアンドドロップして追加

## DX
- プリプロセッサ XR_USE_GRAPHICS_API_D3D12 を定義