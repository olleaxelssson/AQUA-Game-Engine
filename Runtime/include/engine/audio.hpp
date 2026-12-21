#pragma once
#include <functional>
#include <memory>
namespace engine {
// Streams stereo sound from a function that the game supplies. The function runs on the stream's own thread and fills
// `frames` pairs of left and right samples from -1 to 1. Without an audio device the stream is silent and the
// function never runs. shortcut: Windows only (WinMM); other platforms get the silent stream.
class AudioStream {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    static constexpr int rate = 44100;
    explicit AudioStream(std::function<void(float* samples, int frames)> fill);
    ~AudioStream();
    bool working() const;
};
} // namespace engine
