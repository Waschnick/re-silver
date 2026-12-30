#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>

namespace silver {

// Schmale Schnittstelle zum Ton der Filme: die Dekoder (video/smacker, video/avi) liefern Blöcke mit PCM in
// 16 Bit, verschränkt (bei Stereo links, rechts, links, ...). Wer den Ton ausgibt (engine/audio, eigener Baustein),
// meldet einen Rückruf an; ohne Rückruf wird der Ton gar nicht erst dekodiert. Der Block gilt nur während des
// Aufrufs.
struct PcmBlock {
    int track = 0;             // Tonspur (Smacker: 0 bis 6, AVI: Nummer des Tonstroms)
    uint32_t sample_rate = 0;  // Hz
    int channels = 1;          // 1 oder 2
    const int16_t* samples = nullptr;
    size_t frames = 0;         // Abtastzeitpunkte (samples enthält frames x channels Werte)
    double start_seconds = 0;  // Lage des ersten Werts im Film
};

using PcmCallback = std::function<void(const PcmBlock&)>;

// Sound of a film that is decoded ahead of the picture: AviAudioDecoder (video/avi.h) or OgvSound (video/ogv_sound.h).
class FilmSound {
public:
    FilmSound() = default;
    FilmSound(const FilmSound&) = delete;
    FilmSound& operator=(const FilmSound&) = delete;
    FilmSound(FilmSound&&) = delete;
    FilmSound& operator=(FilmSound&&) = delete;
    virtual ~FilmSound() = default;
    // Decodes the next block and hands it to the callback, if there is one; false at the end.
    virtual bool next(const PcmCallback& cb) = 0;
    virtual void rewind() = 0;
    // Seconds decoded so far.
    virtual double seconds_done() const = 0;
};

}  // namespace silver
