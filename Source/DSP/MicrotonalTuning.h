#pragma once

#include <array>
#include <atomic>
#include <string>
#include <vector>

namespace monolith::dsp {

struct TuningTable {
    std::array<float, 128> freqHz {};
    std::string scaleName { "12-TET Equal" };
    std::string kbmName   { "Default A4=440" };
};

class MicrotonalTuning {
public:
    MicrotonalTuning();

    void setPreset(int presetIndex);
    int  getCurrentPreset() const noexcept { return currentPreset.load(std::memory_order_relaxed); }

    bool loadSclFromString(const std::string& sclText, const std::string& name = "Custom.scl");
    bool loadSclFile(const std::string& filePath);

    bool loadKbmFromString(const std::string& kbmText, const std::string& name = "Custom.kbm");
    bool loadKbmFile(const std::string& filePath);
    void resetKbm();

    float getFrequency(int midiNote, float semitoneOffset = 0.0f) const noexcept;
    const TuningTable& getActiveTable() const noexcept;

    std::string getStatusSummary() const;
    std::string getSclText() const { return currentSclText; }
    std::string getKbmText() const { return currentKbmText; }

private:
    struct KbmMapping {
        int mapSize      = 0;     // 0 = identity chromatic mapping
        int firstMidi    = 0;
        int lastMidi     = 127;
        int middleNote   = 60;
        int refNote      = 69;
        double refFreqHz = 440.0;
        int formalOctave = 12;
        std::vector<int> degrees; // -1 means unmapped ('x')
    };

    void rebuildTable();
    static bool parseScl(const std::string& text, std::vector<double>& ratiosOut, std::string& descOut);
    static bool parseKbm(const std::string& text, KbmMapping& mapOut);

    std::array<TuningTable, 2> buffers;
    std::atomic<int> activeSlot { 0 };
    std::atomic<int> currentPreset { 0 };

    std::vector<double> scaleRatios; // 1.0 implied for degree 0, ratios[size-1] is period
    KbmMapping kbm;
    std::string sclLabel { "12-TET Equal" };
    std::string kbmLabel { "Default A4=440" };
    std::string currentSclText;
    std::string currentKbmText;
};

} // namespace monolith::dsp
