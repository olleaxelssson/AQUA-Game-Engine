from pathlib import Path
p=Path("Studio/campaign.hpp")
s=p.read_text(encoding="utf-8-sig").replace('struct Voice {','''inline fs::path exportAudio(const Campaign& config) {
    fs::path folder="Assets/Audio";
    fs::create_directories(folder);
    fs::path output=folder/"Campaign";
    for(int i=2;fs::exists(output);++i)output=folder/("Campaign "+std::to_string(i));
    fs::create_directory(output);
    for(int n=0;n<Count;++n){
        auto data=synth(config.cues[n],config.volume);
        if(data.empty())continue;
        std::ofstream out(output/(std::string(names[n])+".wav"),std::ios::binary);
        out.exceptions(std::ios::failbit|std::ios::badbit);
        auto u32=[&](uint32_t x){for(int i=0;i<4;i++)out.put(char(x>>(8*i)));};
        const auto bytes=uint32_t(data.size()*sizeof(short));
        out.write("RIFF",4);u32(bytes+36);
        out.write("WAVEfmt ",8);u32(16);
        u32(0x00010001); // PCM, mono
        u32(44100);u32(88200);
        u32(0x00100002); // two-byte frames, 16 bits
        out.write("data",4);u32(bytes);
        out.write(reinterpret_cast<const char*>(data.data()),bytes);
        out.close();
    }
    return output;
}
struct Voice {''')
p.write_text(s)
p=Path('Studio/campaign.inl')
s=p.read_text(encoding="utf-8-sig").replace('                if(ui::BeginTabItem("Sound")){','''                bool audioPage=ui::BeginTabItem("Sound");
                check.mark("sound page");
                if(audioPage){''').replace('                    if(soundError)ui::TextWrapped','''                    if(ui::Button("Export WAVs"))action=[this]{campaignStatus="Exported active cues to "+arcade::exportAudio(campaign).generic_string();};
                    check.mark("export wav");
                    ui::SameLine();ui::TextDisabled("44.1 kHz   /   mono   /   16 bit");
                    if(soundError)ui::TextWrapped''')
s=s.replace('ui::SmallButton("Preview"))cue(arcade::Event(i));','ui::SmallButton("Preview"))cue(arcade::Event(i));\\n                            if(i==2)check.mark("hear pickup");'.replace('\\n','\n'))
s=s.replace('        if(muted)return;', '        if(muted && course)return;')
s=s.replace('        if(preview || (campaign.menu && !campaign.stages.empty())){','''        if(preview || (campaign.menu && !campaign.stages.empty())){''')
s=s.replace('            if(!preview)for(int i=0;i<int(campaign.stages.size());++i)','''            if(!preview)for(int i=0;i<int(campaign.stages.size());++i)''')
s=s.replace('            loadStage(index,true);','''            loadStage(index,true);''')
s=s.replace('            if(!campaignStatus.empty())ui::TextWrapped', '            if(!campaignStatus.empty())ui::TextWrapped')
p.write_text(s)
p=Path('Studio/check.hpp')
s=p.read_text().replace('            click(82,"preview menu");','''            click(82,"sound page");
            click(92,"hear pickup");
            click(102,"export wav");
            click(126,"preview menu");''')
p.write_text(s)
p=Path('Studio/game.inl')
s=p.read_text().replace('        if(!menuOpen && ui::IsKeyPressed(ImGuiKey_R,false))','        if(!menuOpen && ui::IsKeyPressed(ImGuiKey_R,false))')
s=s.replace('        label(39 * s, 31 * s, 16, mint, "TIME TRIAL");','''        label(39 * s, 31 * s, 16, mint, stageIndex<0?"TIME TRIAL":std::format("COURSE  {:02} / {:02}",stageIndex+1,campaign.stages.size()));''')
s=s.replace('        if(won && hasNext){','''        if(!menuError.empty())label(w*.5f,h-86*s,17,red,menuError,true);
        if(won && hasNext){''')
p.write_text(s)
p=Path('Studio/main.cpp')
s=p.read_text().replace('        moveAsset(from, to);','        checkStagePath(from);\n        moveAsset(from, to);').replace('                recycle(file);','                checkStagePath(file);\n                recycle(file);')
s=s.replace('    // Renames an asset with its .meta', '''    void checkStagePath(const fs::path& path) const {
        if(!project || extension(path.string())!=".level")return;
        auto matchesPath=[&](const std::string& p){return fs::absolute(p).lexically_normal()==fs::absolute(path).lexically_normal();};
        if(matchesPath(project->level))throw std::runtime_error("Set a different startup scene before moving this file.");
        if(!fs::exists("game.campaign"))return;
        arcade::Campaign saved;
        saved.read();
        for(auto& stage:saved.stages)
            if(matchesPath(stage.path))throw std::runtime_error("Remove this level in Campaign and save the campaign first.");
    }
    // Renames an asset with its .meta''')
p.write_text(s)

