// SPDX-License-Identifier: GPL-2.0-or-later
// Record layouts shared by vigild (writer) and the vigil application (reader).
#pragma once

#include <cstdint>

namespace vigil {

enum RecordFlag : uint16_t {
    FlagStart = 1 << 0,    // first record of a vigild run: the time before it is a gap
    FlagSuspend = 1 << 1,  // taken right before system sleep
    FlagResume = 1 << 2,   // taken right after system sleep
    FlagExternal = 1 << 3, // an external supply (USB, mains) is online
    FlagInvalid = 1 << 4,  // the charge counter could not be read
    FlagStop = 1 << 5,     // last record of a vigild run (shutdown)
};

enum BatteryStatus : uint8_t {
    StatusUnknown = 0,
    StatusCharging,
    StatusDischarging,
    StatusNotCharging,
    StatusFull,
};

// One battery sample. The charge counter of the fuel gauge is continuous
// across system sleep, so the charge difference of two records divided by
// their time difference is the exact average battery current in between.
// Positive charge and current flow into the battery.
struct Record {
    int64_t realtimeMs;  // CLOCK_REALTIME
    int64_t boottimeMs;  // CLOCK_BOOTTIME, counts through system sleep
    int32_t chargeUah;   // power_supply charge_counter
    int32_t currentUa;   // power_supply current_now
    int32_t inputMw;     // power drawn from the external supply, 0 if none or unknown
    uint16_t voltageMv;  // battery voltage
    int16_t tempDeciC;   // battery temperature in 0.1 degree Celsius
    uint16_t brightness; // display brightness in permille, 0 = display off
    uint8_t capacity;    // percent
    uint8_t status;      // BatteryStatus
    uint16_t flags;      // RecordFlag
    uint16_t reserved;
};
static_assert(sizeof(Record) == 40, "Record layout is part of the file format");

// Written after a resume: what woke the system.
struct WakeRecord {
    int64_t realtimeMs;
    int64_t boottimeMs;  // equal to the boottimeMs of the resume Record
    int64_t asleepMs;    // since the suspend Record
    int32_t wakeupIrq;   // /sys/power/pm_wakeup_irq, -1 if unknown
    uint32_t reserved;
    char sources[32];    // handler of the wakeup interrupt, then the device wakeup sources
                         // whose event count rose; comma separated, NUL padded
};
static_assert(sizeof(WakeRecord) == 64, "WakeRecord layout is part of the file format");

constexpr const char *kRunDir = "/run/vigil";
constexpr const char *kStateDir = "/var/lib/vigil";
constexpr const char *kBatteryRing = "battery.ring";
constexpr const char *kWakeRing = "wake.ring";
constexpr const char *kBatteryLog = "battery.log";
constexpr const char *kWakeLog = "wake.log";

} // namespace vigil
