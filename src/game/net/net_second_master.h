// The master server chosen in place of the official one: the settings file's [network] SecondMaster (EI_Plugin's
// NewMaster had a fixed one, the community's), empty for the official ([network] Master Server Name). The multiplayer
// connection screen's chooser sets it.
// More: docs/notes/network.md, "Sessions and messages".
#pragma once

#include "platform/platform.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

class GameBuffer;

namespace net {

struct NetAddress;

namespace second_master {

// The port of the second master when the setting names none.
constexpr int kDefaultPort = 28004;

// The community's master server, the City of the Djunns (EI_Plugin's hat.gipath.org is the same address).
constexpr std::string_view kCommunityMaster = "hat.gipat.ru:28004";

// The harness's address ("host[:port]"), which stands over the settings file's until another is chosen.
void SetAddress(std::string_view address);

// The master servers to choose from: "" (the official), the community's, then the ones written into the settings file
// by hand.
std::vector<std::string> Choices();

// The index in `choices` of the master chosen now.
int ChosenOf(const std::vector<std::string>& choices);

// Whether `address` is the community's master server, by either of its names.
bool IsCommunity(std::string_view address);

// Chooses `address` (one of Choices) from now on and writes the settings file. A host written there by hand is kept
// ([network] OtherMaster) while another is chosen.
void Choose(std::string_view address);

// Checks on a thread whether the chosen master answers (its name is known and it takes a connection), and when it does
// not, the other choices in turn, the official one's name being `official`. Nothing goes to a master before the ones
// ahead of it have failed.
void StartCheck(const std::string& official);

// Takes the check's outcome once it has ended: true when another master than the chosen one answered and is used from
// now on. The settings file keeps the player's choice, and a choice made meanwhile (Choose) drops the check.
bool TakeCheck();

// Whether a second master is chosen (or in use after TakeCheck).
bool Configured();

// Looks the second master up unless it is known: starts the look-up thread (one at a time, at most every 10 s) and
// waits up to 300 ms for it. Its address, or none while it is not known.
std::optional<NetAddress> Find();

// The announcement, after it went to the official master (the buffer as sent): once the second master's address is
// known, the same bytes followed by 0xDEADBEEF, the number of bindings (a byte) and per binding the player's name as
// (length + 1 as a byte, the name, a zero byte) go from `socket` to it.
void CopyAnnouncement(platform::net::Socket socket, const GameBuffer& sent);

} // namespace second_master
} // namespace net
