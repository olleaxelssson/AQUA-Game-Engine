    bool packerOpen = false;
    std::array<MaskChannel, 4> packMasks{{{}, {}, {"", 0, 0}, {}}};

    void packerPanel() {
        if (!packerOpen)
            return;
        ui::SetNextWindowSize({580 * scaleFactor(), 430 * scaleFactor()}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Channel packer", &packerOpen)) {
            ui::TextWrapped("The first file sets the size. Other masks are resized with bilinear filtering. Empty slots use a constant.");
            const char* labels[]{"R  Occlusion", "G  Roughness", "B  Metallic", "A  Alpha"};
            const char* choices[]{"Red", "Green", "Blue", "Alpha"};
            for (int i = 0; i < 4; ++i) {
                ui::PushID(i);
                auto& slot = packMasks[i];
                ui::Separator();
                ui::TextUnformatted(labels[i]);
                ui::SameLine();
                if (ui::Button("Browse..."))
                    if (auto path = pickFile(images); !path.empty())
                        slot.file = path;
                ui::SameLine();
                if (slot.file.empty()) {
                    ui::SetNextItemWidth(150 * scaleFactor());
                    ui::SliderInt("##value", &slot.constant, 0, 255, "%d", ImGuiSliderFlags_AlwaysClamp);
                } else {
                    ui::SetNextItemWidth(100 * scaleFactor());
                    combo("##source", &slot.source, choices, 4);
                    ui::SameLine();
                    if (ui::Button("Clear"))
                        slot.file.clear();
                }
                ui::SameLine();
                ui::Checkbox("Invert", &slot.invert);
                if (!slot.file.empty())
                    ui::TextWrapped("%s", slot.file.c_str());
                ui::PopID();
            }
            ui::Separator();
            ui::TextWrapped("For ORM, use this PNG in both Surface and Occlusion. Set Roughness and Metallic to 1 for full map strength.");
            if (ui::Button("Pack and save PNG..."))
                attempt([&] {
                    auto path = pickFile("PNG image\0*.png\0", true, "png");
                    if (path.empty())
                        return;
                    if (fs::path(path).extension() != ".png" && fs::path(path).extension() != ".PNG")
                        throw std::runtime_error("Choose a .png filename");
                    for (auto& ch : packMasks)
                        if (!ch.file.empty() && fs::exists(path) && fs::equivalent(path, ch.file))
                            throw std::runtime_error("Choose an output separate from your source masks");
                    auto packed = packChannels(packMasks);
                    savePng(packed, path);
                    message = "Packed " + std::to_string(packed.width) + " x " + std::to_string(packed.height) + " to " + path;
                });
        }
        ui::End();
    }
