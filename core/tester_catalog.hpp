// ARMOR-NODE-SOLAR-HMI - the checker: the makes and models a person can choose, the protocol each one speaks and where that protocol comes from.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// A table of constants: it stays in flash and costs no RAM. NO entry has been read from a real unit by the checker; the source says what the reader was written from. A model that
// is not here may still answer to the protocol of its family.
#pragma once
#include <cstddef>
#include <cstdint>

#include "tester_model.hpp"

namespace armor::solarhmi::tester {

enum class Source : std::uint8_t {
  kMaker,       // the maker's own public document
  kCapture,     // answers captured from real units (published or the family's own)
  kCommunity,   // a community description or map: the screen says "not verified"
};

struct Equipment {
  const char* brand;
  const char* model;
  const char* protocol;   // a key of kProtocols
  Source source;
};

constexpr Equipment kEquipment[] = {
    // batteries and battery management systems
    {"Pylontech", "US2000 / US3000 / US5000 (console)", "pylontech-console", Source::kCapture},
    {"Pylontech", "US / UP series (RS485)", "pylontech-rs485", Source::kMaker},
    {"Pylontech", "low voltage series (CAN)", "pylontech-can", Source::kMaker},
    {"Pylontech", "battery pack system (host)", "pylontech-system", Source::kMaker},
    {"Gobel Power", "RN series (RS485)", "pylontech-rs485", Source::kCommunity},
    {"Dyness", "B4850 / B3 48 V (RS485, Pylontech-like, 0x42 and 0x47)", "dyness", Source::kCommunity},
    {"Turbo Energy", "2.4 kWh (RS485, Pylontech-like, 0x42 and 0x47)", "dyness", Source::kCommunity},
    {"Deye / Sol-Ark", "low voltage packs (Pylontech-like CAN)", "pylontech-can", Source::kCommunity},
    {"Seplos / BYD LV", "packs with Pylontech-like CAN", "pylontech-can", Source::kCommunity},
    {"Daly", "Smart BMS (UART)", "daly", Source::kMaker},
    {"Daly", "Smart BMS (RS485)", "daly-rs485", Source::kMaker},
    {"JBD", "Xiaoxiang / Overkill Solar", "jbd", Source::kCommunity},
    {"JK", "JK BMS (RS485 / UART, 4E 57)", "jk", Source::kMaker},
    {"ANT", "ANT-BMS (old and new protocol)", "ant", Source::kCapture},
    {"Victron", "SmartShunt / BMV (VE.Direct)", "vedirect-monitor", Source::kMaker},
    // inverters and solar chargers
    {"Voltronic / MPP Solar", "Axpert / PIP (PI30)", "voltronic-pi30", Source::kMaker},
    {"Easun", "SMV series (PI30)", "voltronic-pi30", Source::kCommunity},
    {"Voltronic", "InfiniSolar V (PI18)", "voltronic-pi18", Source::kMaker},
    {"Voltronic", "LV5048 (PI41)", "voltronic-pi41", Source::kMaker},
    {"Voltronic", "MPPT controller (PI34)", "voltronic-pi34", Source::kMaker},
    {"Voltronic", "old units with no CRC (PI00 / PI16)", "voltronic-pi00", Source::kMaker},
    {"Voltronic", "REVO", "voltronic-revo", Source::kMaker},
    {"Easun / ISolar", "SMG II", "modbus-smg2", Source::kCommunity},
    {"SRNE", "hybrid inverter", "modbus-srne", Source::kCommunity},
    {"SRNE", "ML / MC MPPT controller", "modbus-srne-mppt", Source::kCommunity},
    {"Deye / Sunsynk", "hybrid (register table)", "modbus-table", Source::kCommunity},
    {"Victron", "MPPT charger (VE.Direct)", "vedirect-mppt", Source::kMaker},
    {"Victron", "Phoenix inverter (VE.Direct)", "vedirect-inverter", Source::kMaker},
    // more makes and models; the rebadged ones are marked as community knowledge: a brand sells units of several families, so another reader may be the right one
    {"Voltronic", "Axpert MAX / MAX II, MKS II-IV, VM IV (PI30 MAX)", "voltronic-pi30max", Source::kMaker},
    {"Voltronic", "InfiniSolar 5 kW / LV 6K / WP / TWIN (PI17)", "voltronic-pi17", Source::kMaker},
    {"Voltronic", "SUNNY hybrids (PI16)", "voltronic-pi00", Source::kMaker},
    {"MPP Solar", "PIP / LVX / MPI (PI30)", "voltronic-pi30", Source::kCommunity},
    {"PowMr / Powland / Powgrow", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"Vevor", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"Anenji", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"Sumry", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"Kodak", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"Mecer", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"Effekta", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"FSP", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"Primo", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"EDECOA", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"Crown Micro", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"Sungoldpower", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"MUST (older)", "Voltronic-based models (PI30)", "voltronic-pi30", Source::kCommunity},
    {"PowMr", "HF / HVM series (SRNE Modbus)", "modbus-srne", Source::kCommunity},
    {"Easun", "SMX II / HYP (SRNE Modbus)", "modbus-srne", Source::kCommunity},
    {"Sumry", "SRNE-based models (SRNE Modbus)", "modbus-srne", Source::kCommunity},
    {"Y&H", "SRNE-based models (SRNE Modbus)", "modbus-srne", Source::kCommunity},
    {"EcoWorthy", "SRNE-based models (SRNE Modbus)", "modbus-srne", Source::kCommunity},
    {"MakeskyBlue", "SRNE-based models (SRNE Modbus)", "modbus-srne", Source::kCommunity},
    {"Anenji", "SRNE-based models (SRNE Modbus)", "modbus-srne", Source::kCommunity},
    {"Sungoldpower", "SRNE-based models (SRNE Modbus)", "modbus-srne", Source::kCommunity},
    {"Growatt", "SPH / TL grid and hybrid (not SPF)", "modbus-growatt", Source::kMaker},
    {"Dyness", "low voltage packs (Pylontech-like CAN)", "pylontech-can", Source::kCommunity},
    {"Pytes", "low voltage packs (Pylontech-like CAN)", "pylontech-can", Source::kCommunity},
};
constexpr std::size_t kEquipmentCount = sizeof(kEquipment) / sizeof(kEquipment[0]);

inline std::size_t equipment_count(Kind kind) {
  std::size_t n = 0;
  for (const Equipment& e : kEquipment) {
    const ProtocolInfo* p = protocol(e.protocol);
    if (p != nullptr && p->kind == kind) ++n;
  }
  return n;
}

// The index in kEquipment of the n-th entry of a kind; kEquipmentCount when there is none.
inline std::size_t equipment_index(Kind kind, std::size_t nth) {
  for (std::size_t i = 0; i < kEquipmentCount; ++i) {
    const ProtocolInfo* p = protocol(kEquipment[i].protocol);
    if (p == nullptr || p->kind != kind) continue;
    if (nth-- == 0) return i;
  }
  return kEquipmentCount;
}

}  // namespace armor::solarhmi::tester
