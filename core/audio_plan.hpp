// ARMOR-NODE-SOLAR-HMI - what the speaker says and when: the beeps of an alarm, of a question and of a cut in the chain of batteries, the recorded messages kept on the microSD card,
// and the level of the microphone test. No hardware: main/audio.cpp plays. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace armor::solarhmi::sound {

constexpr int kRate = 16000;
constexpr int kDefaultVolume = 60;
constexpr std::size_t kMaxClipBytes = 512 * 1024;   // sixteen seconds

enum class Event { kAlarm, kQuestion, kChainCut, kBatteryLow, kBatteryAlarm, kInverterAlarm };

// The name of the file of an event's spoken message.
inline const char* name_of(Event event) {
  switch (event) {
    case Event::kAlarm: return "alarm";
    case Event::kQuestion: return "question";
    case Event::kChainCut: return "chain_cut";
    case Event::kBatteryLow: return "battery_low";
    case Event::kBatteryAlarm: return "battery_alarm";
    case Event::kInverterAlarm: return "inverter_alarm";
  }
  return "alarm";
}

// The card holds /armor-audio/<language>/<event>.wav (16 kHz, one channel, 16 bits).
inline std::string clip_path(std::string_view language, Event event) { return "/armor-audio/" + std::string(language) + "/" + name_of(event) + ".wav"; }

struct Tone {
  int hz;   // 0: silence
  int ms;
};

inline std::vector<Tone> tones_of(Event event) {
  switch (event) {
    case Event::kAlarm: return {{740, 140}, {988, 140}, {740, 140}, {988, 140}, {740, 140}, {988, 140}};
    case Event::kQuestion: return {{660, 100}, {0, 40}, {990, 140}};
    case Event::kChainCut: return {{988, 220}, {0, 80}, {523, 300}};
    case Event::kBatteryLow: return {{523, 160}, {0, 60}, {392, 260}};
    case Event::kBatteryAlarm: return {{740, 140}, {988, 140}, {740, 140}, {988, 140}};
    case Event::kInverterAlarm: return {{988, 140}, {740, 140}, {988, 140}, {740, 140}};
  }
  return {};
}

// The samples of the tones, each with a short ramp at both ends so that it does not click.
inline std::vector<std::int16_t> samples_of(const std::vector<Tone>& tones) {
  std::vector<std::int16_t> out;
  for (const Tone& tone : tones) {
    const std::size_t count = static_cast<std::size_t>(kRate) * static_cast<std::size_t>(tone.ms) / 1000;
    const std::size_t ramp = count / 4 < 160 ? count / 4 : 160;
    for (std::size_t i = 0; i < count; ++i) {
      float envelope = 1.0f;
      if (ramp > 0 && i < ramp) envelope = static_cast<float>(i) / static_cast<float>(ramp);
      else if (ramp > 0 && count - i < ramp) envelope = static_cast<float>(count - i) / static_cast<float>(ramp);
      const float value = tone.hz == 0 ? 0.0f : std::sin(6.2831853f * static_cast<float>(tone.hz) * static_cast<float>(i) / static_cast<float>(kRate));
      out.push_back(static_cast<std::int16_t>(value * envelope * 26000.0f));
    }
  }
  return out;
}

// Where the samples of a WAV file are: PCM, one channel, 16 bits, 16 kHz. False for anything else.
inline bool wav_data(const std::uint8_t* file, std::size_t size, std::size_t& offset, std::size_t& length) {
  const auto u16 = [file](std::size_t at) { return static_cast<std::uint32_t>(file[at] | (file[at + 1] << 8)); };
  const auto u32 = [&u16](std::size_t at) { return u16(at) | (u16(at + 2) << 16); };
  const auto is = [file](std::size_t at, const char* tag) { return std::string_view(reinterpret_cast<const char*>(file + at), 4) == tag; };
  if (file == nullptr || size < 44 || size > kMaxClipBytes || !is(0, "RIFF") || !is(8, "WAVE")) return false;
  bool format = false;
  std::size_t at = 12;
  while (at + 8 <= size) {
    const std::size_t chunk = u32(at + 4);
    if (chunk > size - at - 8) return false;
    if (is(at, "fmt ")) {
      if (chunk < 16 || u16(at + 8) != 1 || u16(at + 10) != 1 || u32(at + 12) != static_cast<std::uint32_t>(kRate) || u16(at + 22) != 16) return false;
      format = true;
    } else if (is(at, "data")) {
      offset = at + 8;
      length = chunk - chunk % 2;
      return format && length > 0;
    }
    at += 8 + chunk + (chunk & 1);
  }
  return false;
}

// What the screen shows now, as far as a sound goes.
struct Now {
  int alarms = 0;          // alarms at the level of an alarm or a fault
  bool question = false;   // a question waits for an answer
  bool chain_cut = false;  // the warning of a cut in the chain of batteries is on the screen
  bool battery_low = false;
  int battery_alarms = 0;  // of `alarms`, those about a battery (a module or a cell)
  int inverter_alarms = 0; // of `alarms`, those about anything else (an inverter, a charger); the rest of `alarms` is only counted as an alarm
  std::set<std::string> battery_keys{}, other_keys{};   // which alarms they are (equipment, module, cell and code), so that one that begins as another ends is still heard
};

// A sound once when something begins (or when there are more alarms than before), never again while it lasts.
class Watch {
 public:
  std::vector<Event> look(const Now& now) {
    std::vector<Event> out;
    // an alarm about a battery or an inverter says which; any other new alarm says only that there is one
    const auto fresh = [](const std::set<std::string>& is, const std::set<std::string>& was) {
      return std::any_of(is.begin(), is.end(), [&](const std::string& key) { return was.count(key) == 0; });
    };
    const bool battery = now.battery_alarms > before_.battery_alarms || fresh(now.battery_keys, before_.battery_keys);
    const bool inverter = now.inverter_alarms > before_.inverter_alarms || fresh(now.other_keys, before_.other_keys);
    if (battery) out.push_back(Event::kBatteryAlarm);
    if (inverter) out.push_back(Event::kInverterAlarm);
    if (!battery && !inverter && now.alarms > before_.alarms) out.push_back(Event::kAlarm);
    if (now.question && !before_.question) out.push_back(Event::kQuestion);
    if (now.chain_cut && !before_.chain_cut) out.push_back(Event::kChainCut);
    if (now.battery_low && !before_.battery_low) out.push_back(Event::kBatteryLow);
    before_ = now;
    return out;
  }

 private:
  Now before_;
};

// The level of the microphone, 0 to 100: the strength of the samples, from -60 dB of full scale to 0 dB, without the constant part.
inline int level_of(const std::int16_t* samples, std::size_t count) {
  if (samples == nullptr || count == 0) return 0;
  double mean = 0;
  for (std::size_t i = 0; i < count; ++i) mean += samples[i];
  mean /= static_cast<double>(count);
  double power = 0;
  for (std::size_t i = 0; i < count; ++i) power += (samples[i] - mean) * (samples[i] - mean);
  const double rms = std::sqrt(power / static_cast<double>(count)) / 32768.0;
  if (rms <= 0.001) return 0;
  const double level = (20.0 * std::log10(rms) + 60.0) * 100.0 / 60.0;
  return level >= 100.0 ? 100 : static_cast<int>(level);
}

}  // namespace armor::solarhmi::sound
