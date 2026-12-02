# Vigil

Battery current and energy over time on a Linux phone.

A small service records the battery's fuel gauge; a Kirigami application shows the live battery current and a
zoomable history: how much charge and energy went into or out of the battery over any range, how much of it was
spent asleep, awake with the display on or off, and what woke the phone.

## How it measures

The fuel gauge's coulomb counter (`charge_counter` of the battery's power supply) is integrated in hardware and keeps
counting while the system sleeps. The charge difference of two samples divided by their time difference is therefore
the exact average battery current in between, including system sleep, where nothing in software can run. vigild takes
a sample every 10 s while the system is awake and one right before and right after every system sleep (logind
`PrepareForSleep` with a delay inhibitor), so each sleep becomes one interval with its own average. vigild never wakes
the system itself.

Limits:
- Only the battery is measured. With a cable connected the battery current is the charge current, not the
  consumption; where the charger exposes its input ADC (MediaTek MT6360) the power drawn from the cable is recorded
  too.
- The result is as accurate as the fuel gauge's calibration.
- Driver requirements: a `Battery` power supply with `charge_counter` (µAh, continuous across sleep, positive
  into the battery), `current_now`, `voltage_now`; optional `temp`, `capacity`, `status`. Tested only on the
  Motorola Moto G60s with mainline Linux.

## Storage

Samples are fixed size records (40 bytes) with their own timestamps (`CLOCK_REALTIME` for display,
`CLOCK_BOOTTIME` for durations) in a ring buffer in a memory mapped file in `/run/vigil` (tmpfs): adding a sample is
a memory write. The ring holds 30 days at the sampling interval of the awake system, about 10 MiB. Once a day and when
the service stops (shutdown), new records are appended to `/var/lib/vigil`; after boot the ring is filled from there.
The application maps the ring read-only. A crash loses at most the records since the last daily write.

Wake events (the handler of `/sys/power/pm_wakeup_irq` where available and the wakeup sources of devices whose
event count rose across a sleep) go into a second ring of the same kind.

## Application

- **Current**: live battery current or power (read once a second while shown), the history chart (pinch or wheel to
  zoom, drag to scroll, tap for a cursor with guide lines, double tap to remove it) with the charge and energy in and
  out and the average over the visible range. Backgrounds mark sleep, cable and gaps (phone off or not recorded); a
  strip at the bottom marks the display on.
- **Battery**: charge, voltage, temperature, learned against design capacity, cycles over the recording, time left
  from the average of the last three hours, the last 24 hours split into display on, awake with display off and
  asleep.
- **Sleep**: share of time asleep, the average current asleep and awake, and every sleep with its duration, average
  current and wake source.

## Building

    cmake -B build -DCMAKE_INSTALL_PREFIX=/usr && make -C build

Needs Qt 6 (Core, DBus, Gui, Qml, Quick, QuickControls2) and KF6 I18n, at runtime Kirigami. Installs `vigild` to
`libexec`, the system unit `vigil.service`, the application `vigil` with its desktop file and icon. `debian/build.sh`
builds the Debian package in a container. `VIGIL_SYSFS_ROOT` and `VIGIL_RUN_DIR` point both programs at a copy of
sysfs and another ring directory for testing.

## License

GPL-2.0-or-later. Parts of this project were written with the help of an AI assistant.
