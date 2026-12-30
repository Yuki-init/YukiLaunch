#pragma once
// Power: sleep, restart and turn off, through systemd, which asks polkit whether this user may.
#include <QString>

namespace power {

bool canSleep(); // the kernel offers it
// "suspend", "reboot" or "poweroff". For --dry-run, and without a real screen (tests), only a line in the log.
void run(const QString &verb);
void setDryRun(bool on);

} // namespace power
