// ARMOR-NODE-SOLAR-HMI - the look for a newer release on GitHub, once a day, and the installation a person asks for by a touch. The look only says that there is one (the settings page shows
// it); nothing is installed without the touch, and an image is installed only if core/update_policy.hpp accepts it (signed with the key of the releases, for this board, newer).
// NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>

namespace armor::solarhmi::update_check {

// Starts the task that looks a minute and a half after the start and then once a day (a look that failed is repeated after ten minutes). Does nothing when `enabled` is false.
void start(bool enabled);

// The tag of a newer release ("v0.0.5"), or "" when there is none or no look has succeeded yet.
std::string available();

// "" , "installing", "restarting" or "failed:<reason>".
std::string state();

// The last look at GitHub: how many seconds ago it was (-1 when there has been none yet) and why it failed ("" when it worked): "no_answer", "low_memory", "http_403", "bad_answer".
struct Look {
  long age_s = -1;
  std::string reason;
  std::string latest;   // the tag of the latest release the last good look read, newer or not
};
Look last_look();

// Starts the installation of the release that `available()` names, in a task of its own; the screen restarts by itself when the new image is set to start. False when there is nothing to install or
// an installation is under way.
bool install();

// Looks at GitHub now, also with the daily look off (a person asked). False while a look or an install is under way, or when no task could be made.
bool check_now();
bool checking();

// An image sent by a browser is an install like any other: while it runs the screen shows it and no other one starts. `end_upload` takes the reason it failed, "" when the new image
// will start at the next restart.
bool begin_upload();
void end_upload(const std::string& error);

}  // namespace armor::solarhmi::update_check
