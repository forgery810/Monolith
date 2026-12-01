#include "MicrotonalTuning.h"
#include "DspUtils.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace monolith::dsp {

namespace {

int floorDiv(int a, int b) noexcept {
    int d = a / b;
    int r = a % b;
    if (r != 0 && ((r < 0) != (b < 0)))
        --d;
    return d;
}

int floorMod(int a, int b) noexcept {
    int r = a % b;
    if (r < 0)
        r += std::abs(b);
    return r;
}

std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos)
        return {};
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

std::string firstToken(const std::string& s) {
    std::string t = trim(s);
    size_t ws = t.find_first_of(" \t\r\n");
    return ws == std::string::npos ? t : t.substr(0, ws);
}

double centsToRatio(double cents) noexcept {
    return std::pow(2.0, cents / 1200.0);
}

} // namespace

MicrotonalTuning::MicrotonalTuning() {
    setPreset(0);
}

void MicrotonalTuning::setPreset(int presetIndex) {
    const int clamped = std::max(0, std::min(6, presetIndex));
    if (clamped == 6 && !currentSclText.empty()) {
        currentPreset.store(6, std::memory_order_relaxed);
        rebuildTable();
        return;
    }

    currentPreset.store(clamped, std::memory_order_relaxed);
    resetKbm();
    scaleRatios.clear();

    switch (clamped) {
        case 0: { // 12-TET Equal
            sclLabel = "12-TET Equal";
            for (int i = 1; i <= 12; ++i)
                scaleRatios.push_back(centsToRatio(100.0 * i));
            break;
        }
        case 1: { // Just Intonation (5-limit chromatic)
            sclLabel = "Just Intonation (5-Lim)";
            scaleRatios = {
                16.0 / 15.0, 9.0 / 8.0, 6.0 / 5.0, 5.0 / 4.0,
                4.0 / 3.0, 45.0 / 32.0, 3.0 / 2.0, 8.0 / 5.0,
                5.0 / 3.0, 9.0 / 5.0, 15.0 / 8.0, 2.0
            };
            break;
        }
        case 2: { // Slendro 5-Tone (dark industrial Javanese approx)
            sclLabel = "Slendro 5-Tone";
            scaleRatios = {
                centsToRatio(232.0),
                centsToRatio(475.0),
                centsToRatio(720.0),
                centsToRatio(955.0),
                2.0
            };
            break;
        }
        case 3: { // Dark Phrygian (7-tone microtonal Maqam Hijaz/Phrygian hybrid)
            sclLabel = "Dark Phrygian";
            scaleRatios = {
                18.0 / 17.0,
                5.0 / 4.0,
                4.0 / 3.0,
                3.0 / 2.0,
                128.0 / 81.0,
                16.0 / 9.0,
                2.0
            };
            break;
        }
        case 4: { // Bohlen-Pierce (13 steps per tritave 3/1)
            sclLabel = "Bohlen-Pierce (3:1)";
            for (int i = 1; i <= 13; ++i)
                scaleRatios.push_back(std::pow(3.0, static_cast<double>(i) / 13.0));
            break;
        }
        case 5: { // Hydrophone Harmonic (spectral odd/sub-harmonic cluster)
            sclLabel = "Hydrophone Harmonic";
            scaleRatios = {
                9.0 / 8.0, 7.0 / 6.0, 5.0 / 4.0, 11.0 / 8.0,
                3.0 / 2.0, 13.0 / 8.0, 7.0 / 4.0, 15.0 / 8.0, 2.0
            };
            break;
        }
        default: { // Custom fallback
            sclLabel = "12-TET Equal";
            for (int i = 1; i <= 12; ++i)
                scaleRatios.push_back(centsToRatio(100.0 * i));
            break;
        }
    }

    rebuildTable();
}

bool MicrotonalTuning::parseScl(const std::string& text, std::vector<double>& ratiosOut, std::string& descOut) {
    std::istringstream iss(text);
    std::string line;
    std::vector<std::string> lines;

    while (std::getline(iss, line)) {
        std::string t = trim(line);
        if (!t.empty() && t[0] == '!')
            continue;
        lines.push_back(t);
    }

    if (lines.size() < 2)
        return false;

    descOut = lines[0].empty() ? "Custom Scale" : lines[0];
    char* endPtr = nullptr;
    long count = std::strtol(lines[1].c_str(), &endPtr, 10);
    if (endPtr == lines[1].c_str() || count < 0 || count > 256)
        return false;

    ratiosOut.clear();
    if (count == 0) {
        ratiosOut.push_back(2.0);
        return true;
    }

    for (long i = 0; i < count; ++i) {
        const size_t idx = 2 + static_cast<size_t>(i);
        if (idx >= lines.size())
            break;
        std::string tok = firstToken(lines[idx]);
        if (tok.empty())
            continue;

        if (tok.find('.') != std::string::npos) {
            double cents = std::strtod(tok.c_str(), &endPtr);
            if (endPtr == tok.c_str())
                return false;
            ratiosOut.push_back(centsToRatio(cents));
        } else if (tok.find('/') != std::string::npos) {
            size_t slash = tok.find('/');
            double num = std::strtod(tok.substr(0, slash).c_str(), nullptr);
            double den = std::strtod(tok.substr(slash + 1).c_str(), nullptr);
            if (num <= 0.0 || den <= 0.0)
                return false;
            ratiosOut.push_back(num / den);
        } else {
            double val = std::strtod(tok.c_str(), &endPtr);
            if (endPtr == tok.c_str() || val <= 0.0)
                return false;
            ratiosOut.push_back(val);
        }
    }

    return !ratiosOut.empty();
}

bool MicrotonalTuning::parseKbm(const std::string& text, KbmMapping& mapOut) {
    std::istringstream iss(text);
    std::string line;
    std::vector<std::string> lines;

    while (std::getline(iss, line)) {
        std::string t = trim(line);
        if (t.empty() || t[0] == '!')
            continue;
        lines.push_back(t);
    }

    if (lines.size() < 7)
        return false;

    auto parseInt = [](const std::string& s, int& out) {
        std::string tok = firstToken(s);
        if (tok.empty()) return false;
        char* end = nullptr;
        long v = std::strtol(tok.c_str(), &end, 10);
        if (end == tok.c_str()) return false;
        out = static_cast<int>(v);
        return true;
    };

    KbmMapping m;
    if (!parseInt(lines[0], m.mapSize)) return false;
    if (!parseInt(lines[1], m.firstMidi)) return false;
    if (!parseInt(lines[2], m.lastMidi)) return false;
    if (!parseInt(lines[3], m.middleNote)) return false;
    if (!parseInt(lines[4], m.refNote)) return false;
    {
        std::string tok = firstToken(lines[5]);
        char* end = nullptr;
        m.refFreqHz = std::strtod(tok.c_str(), &end);
        if (end == tok.c_str() || m.refFreqHz <= 0.0) return false;
    }
    if (!parseInt(lines[6], m.formalOctave)) return false;

    m.mapSize = std::max(0, std::min(128, m.mapSize));
    m.formalOctave = std::max(1, m.formalOctave);
    m.degrees.clear();

    for (size_t i = 7; i < lines.size() && static_cast<int>(m.degrees.size()) < m.mapSize; ++i) {
        std::string tok = firstToken(lines[i]);
        if (tok == "x" || tok == "X") {
            m.degrees.push_back(-1);
        } else {
            int deg = 0;
            if (parseInt(tok, deg))
                m.degrees.push_back(deg);
            else
                m.degrees.push_back(-1);
        }
    }

    mapOut = std::move(m);
    return true;
}

bool MicrotonalTuning::loadSclFromString(const std::string& sclText, const std::string& name) {
    std::vector<double> ratios;
    std::string desc;
    if (!parseScl(sclText, ratios, desc))
        return false;

    scaleRatios = std::move(ratios);
    sclLabel = name.empty() ? desc : name;
    currentSclText = sclText;
    currentPreset.store(6, std::memory_order_relaxed);
    rebuildTable();
    return true;
}

bool MicrotonalTuning::loadSclFile(const std::string& filePath) {
    std::ifstream in(filePath);
    if (!in.is_open())
        return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    size_t slash = filePath.find_last_of("/\\");
    std::string base = slash == std::string::npos ? filePath : filePath.substr(slash + 1);
    return loadSclFromString(ss.str(), base);
}

bool MicrotonalTuning::loadKbmFromString(const std::string& kbmText, const std::string& name) {
    KbmMapping parsed;
    if (!parseKbm(kbmText, parsed))
        return false;

    kbm = std::move(parsed);
    kbmLabel = name.empty() ? "Custom.kbm" : name;
    currentKbmText = kbmText;
    rebuildTable();
    return true;
}

bool MicrotonalTuning::loadKbmFile(const std::string& filePath) {
    std::ifstream in(filePath);
    if (!in.is_open())
        return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    size_t slash = filePath.find_last_of("/\\");
    std::string base = slash == std::string::npos ? filePath : filePath.substr(slash + 1);
    return loadKbmFromString(ss.str(), base);
}

void MicrotonalTuning::resetKbm() {
    kbm = KbmMapping{};
    kbmLabel = "Default A4=440";
    currentKbmText.clear();
}

void MicrotonalTuning::rebuildTable() {
    if (scaleRatios.empty()) {
        for (int i = 1; i <= 12; ++i)
            scaleRatios.push_back(centsToRatio(100.0 * i));
    }

    const int nDegrees = static_cast<int>(scaleRatios.size());
    const double periodRatio = scaleRatios.back() > 0.0 ? scaleRatios.back() : 2.0;

    auto degreeRatio = [&](int absDegree) -> double {
        const int oct = floorDiv(absDegree, nDegrees);
        const int deg = floorMod(absDegree, nDegrees);
        const double r = (deg == 0) ? 1.0 : scaleRatios[static_cast<size_t>(deg - 1)];
        return r * std::pow(periodRatio, static_cast<double>(oct));
    };

    auto mapMidiToAbsDegree = [&](int midi, bool& mapped) -> int {
        if (midi < kbm.firstMidi || midi > kbm.lastMidi) {
            mapped = false;
            return 0;
        }
        const int rel = midi - kbm.middleNote;
        if (kbm.mapSize == 0 || kbm.degrees.empty()) {
            mapped = true;
            return rel;
        }
        const int oct = floorDiv(rel, kbm.mapSize);
        const int idx = floorMod(rel, kbm.mapSize);
        if (idx >= static_cast<int>(kbm.degrees.size()) || kbm.degrees[static_cast<size_t>(idx)] < 0) {
            mapped = false;
            return 0;
        }
        mapped = true;
        return oct * kbm.formalOctave + kbm.degrees[static_cast<size_t>(idx)];
    };

    bool refMapped = false;
    int refAbsDeg = mapMidiToAbsDegree(kbm.refNote, refMapped);
    if (!refMapped)
        refAbsDeg = kbm.refNote - kbm.middleNote;

    const double refScaleRatio = degreeRatio(refAbsDeg);
    const double middleFreqHz = kbm.refFreqHz / (refScaleRatio > 0.0 ? refScaleRatio : 1.0);

    const int nextSlot = 1 - activeSlot.load(std::memory_order_acquire);
    auto& table = buffers[static_cast<size_t>(nextSlot)];
    table.scaleName = sclLabel;
    table.kbmName = kbmLabel;

    double lastValidFreq = middleFreqHz;
    for (int m = 0; m < 128; ++m) {
        bool mapped = false;
        const int absDeg = mapMidiToAbsDegree(m, mapped);
        double f = lastValidFreq;
        if (mapped) {
            f = middleFreqHz * degreeRatio(absDeg);
            lastValidFreq = f;
        } else {
            // Interpolate cleanly for unmapped keys so drone oscillators never jump to DC/NaN
            f = middleFreqHz * degreeRatio(m - kbm.middleNote);
        }
        table.freqHz[static_cast<size_t>(m)] = clampf(static_cast<float>(f), 8.0f, 18000.0f);
    }

    activeSlot.store(nextSlot, std::memory_order_release);
}

const TuningTable& MicrotonalTuning::getActiveTable() const noexcept {
    const int slot = activeSlot.load(std::memory_order_acquire);
    return buffers[static_cast<size_t>(slot)];
}

float MicrotonalTuning::getFrequency(int midiNote, float semitoneOffset) const noexcept {
    const int clamped = std::max(0, std::min(127, midiNote));
    const float base = getActiveTable().freqHz[static_cast<size_t>(clamped)];
    if (std::abs(semitoneOffset) < 1.0e-5f)
        return base;
    return clampf(base * std::pow(2.0f, semitoneOffset / 12.0f), 8.0f, 18000.0f);
}

std::string MicrotonalTuning::getStatusSummary() const {
    const auto& tbl = getActiveTable();
    return tbl.scaleName + " | " + tbl.kbmName;
}

} // namespace monolith::dsp
