#pragma once
// Plays the sounds that a level's objects make (see engine::SoundSource).
#include "audio.hpp"
#include "component.hpp"
#include <array>
#include <filesystem>
namespace engine {
// A decoded sound: left and right samples in turn, at AudioStream::rate.
struct SoundClip {
    std::vector<short> samples;
};
// Reads a .wav file (whole numbers of 8 to 32 bits, or 32-bit decimals), .ogg with Vorbis sound, or .mp3, .m4a and .flac with the decoders of Windows.
// 1 or 2 channels. Throws for other files.
SoundClip loadSound(const std::filesystem::path& file);
// The sounds of a level's objects, by file. A sound that cannot be read is logged and left out.
using SoundClips = std::map<std::string, std::shared_ptr<const SoundClip>>;
SoundClips loadSounds(const Level& level); // Without long music, which Sounds reads while it plays.
// Plays the sounds of a level's objects around the camera: quieter with distance, and to the left or right. Make one with
// the Components.
class Sounds {
    friend SoundClips loadSounds(const Level& level);
    struct Data;
    std::unique_ptr<Data> data;
    void open(); // The device, when there is something to hear.
    void hear(Components& world); // What the scripts want to play.
    void blast(const std::string& file, Vec3 at, float volume, float pitch, float reach); // Once, at a place. reach 0: everywhere.

  public:
    explicit Sounds(const Level& level, bool audible = true); // false: no audio device, for automated runs.
    ~Sounds();
    // Parts of a level that come and go, see Regions. clips: made earlier, by a job.
    void add(const std::vector<size_t>& objects, const Level& level, const SoundClips& clips);
    void remove(const std::vector<size_t>& objects);
    void leave(const std::vector<size_t>& objects, Components& world); // As remove(), but sounds that do not repeat go on to their end, where they are.
    void copy(size_t from, size_t to); // The new object has the sound of the other one.
    // Once each frame. places: the objects' world matrices, from Physics::matrices.
    void update(Components& world, const std::vector<Matrix>& places, const Camera& ear, bool paused = false);
    void volume(float volume); // Of everything, 0 to 1.
    void headphones(bool on);  // For ears instead of speakers: one also hears what is behind, above and below. Off at the start.
    void volume(SoundBus bus, float volume); // Of one channel of the mixer: what the player chose. It comes on top of what the level says.
    void tune(SoundBus bus, std::map<std::string, float> values); // As its SoundBus without a channel, for the window Mixer. Empty: as the level says.
    std::array<float, size_t(SoundBus::Count) + 1> levels(); // The loudest sample of each since the last call, and of everything at the end.
    void play(size_t object, float volume = 1, float from = 0, float pitch = 1, size_t slot = 0); // slot: see soundsOf. from: seconds after the beginning. pitch: 2 is twice as fast and an octave higher. Volume 0 fades it out.
    size_t playing() const;
    std::vector<MemoryUse> memory() const; // Of the files that it holds.
    void mix(float* samples, int frames); // Adds to the samples. The audio device calls it.
};
} // namespace engine
