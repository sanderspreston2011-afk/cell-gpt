#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
./build.sh
[ -d llama.cpp ] || git clone --depth 1 https://github.com/ggml-org/llama.cpp
cmake -S llama.cpp -B llama.cpp/build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DGGML_NATIVE=OFF -DGGML_VULKAN=ON -DLLAMA_BUILD_UI=OFF -DLLAMA_BUILD_WEBUI=OFF
cmake --build llama.cpp/build --target llama-server -j4
[ -x linuxdeploy ] || { curl -fL -o linuxdeploy https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage; chmod +x linuxdeploy; }
rm -rf AppDir
mkdir -p AppDir/usr/bin
cp system_prompt.txt AppDir/usr/bin/
ARCH=x86_64 NO_STRIP=1 APPIMAGE_EXTRACT_AND_RUN=1 LDAI_OUTPUT=Cell_GPT-x86_64.AppImage ./linuxdeploy --appdir AppDir -e cell-tour -e llama.cpp/build/bin/llama-server -d cell-tour.desktop -i cell-tour.svg --output appimage
echo "Built $(pwd)/Cell_GPT-x86_64.AppImage"
