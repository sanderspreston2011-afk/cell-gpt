# Cell GPT

A 3D animal cell that gives you a guided tour of its organelles. A local Qwen 3.5 4B model, served by llama.cpp, speaks as the cell, answers your questions and moves the camera.

## Build

```bash
sudo pacman -S --needed base-devel git cmake curl raylib nlohmann-json fontconfig openssl fuse2 vulkan-headers vulkan-icd-loader spirv-headers shaderc
./build.sh
./cell-tour
```

Run `./make-appimage.sh` to produce `Cell_GPT-x86_64.AppImage`, which bundles a Vulkan build of `llama-server`.

On first launch, click Install to download the model (about 3 GB) to `~/.config/cell-tour`.

## License

MIT
