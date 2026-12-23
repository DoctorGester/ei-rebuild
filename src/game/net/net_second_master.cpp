// The second master server (net_second_master.h): the choice, its look-up and the copy of the announcements. The
// sockets are the platform's; the times are the real clock's, not the game's.
#include "game/net/net_second_master.h"

#include "game/app/settings.h"
#include "game/net/net_session.h"
#include "engine/core/coder.h"
#include "game/net/net_messages.h"

#include "lib/str.h"
#include "lib/text_case.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <future>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace net::second_master {

namespace {

namespace sockets = platform::net;
using Clock = std::chrono::steady_clock;

constexpr std::string_view kCommunityHosts[] = {"hat.gipat.ru", "hat.gipath.org"};
constexpr auto kRetry = std::chrono::seconds(10);           // a new look-up at most every 10 s
constexpr auto kWait = std::chrono::milliseconds(300);      // Find waits this long for the look-up
constexpr int kConnectSteps = 30, kConnectStep = 100000;    // a check's connection: 30 x 0.1 s
constexpr std::uint32_t kCopyMark = 0xDEADBEEFu;            // between the announcement and the names

// The chosen master's address, once known, and its look-up. Another choice starts from a new one: the thread of a
// look-up left behind ends with nobody reading its answer.
struct Search {
    std::optional<NetAddress> address;
    std::future<std::optional<NetAddress>> lookUp;   // under way, or ended and not yet taken into `address`
    std::optional<Clock::time_point> started;      // the last look-up's start
};
Search g_search;

// A master server that answered a check: its place among the choices, its setting and its address.
struct Answering {
    int choice = 0;
    std::string setting;
    NetAddress address;
};
std::future<std::optional<Answering>> g_check;   // under way, or ended and not yet taken
std::optional<std::string> g_inUse;              // the master used in place of the setting's, which did not answer

// The harness's address (a function static: the harness sets it before this file's static constructors may have run).
std::string& Override() {
    static std::string address;
    return address;
}

// The player's choice, and the master in use: the same unless the chosen one did not answer.
std::string Chosen() {
    return Override().empty() ? ::settings::GetString(::settings::kNetwork, "SecondMaster") : Override();
}

std::string Setting() { return g_inUse ? *g_inUse : Chosen(); }

bool WrittenByHand(std::string_view address) { return !address.empty() && !IsCommunity(address); }

// A look-up thread unless the address is known, one runs, or the last started under 10 s ago.
void StartLookUp() {
    const std::string setting = Setting();
    if (setting.empty() || g_search.address || g_search.lookUp.valid()) return;
    const Clock::time_point now = Clock::now();
    if (g_search.started && now - *g_search.started < kRetry) return;
    g_search.started = now;
    std::promise<std::optional<NetAddress>> answer;
    std::future<std::optional<NetAddress>> lookUp = answer.get_future();
    try {
        std::thread([setting, answer = std::move(answer)]() mutable {
            NetAddress found{};
            answer.set_value(found.Parse(setting, kDefaultPort) ? std::optional(found) : std::nullopt);
        }).detach();
    } catch (const std::system_error&) {
        return;   // no thread: another try after kRetry
    }
    g_search.lookUp = std::move(lookUp);
}

// The answer of a look-up that ended within `wait`.
void TakeAnswer(std::chrono::milliseconds wait) {
    if (!g_search.lookUp.valid() || g_search.lookUp.wait_for(wait) != std::future_status::ready) return;
    g_search.address = g_search.lookUp.get();   // the look-up is no longer valid
}

// Whether a server at `address` takes a connection within 3 s.
bool Connects(const NetAddress& address) {
    const sockets::Socket socket = sockets::Open(sockets::Kind::Tcp);
    if (socket == sockets::kNoSocket) return false;
    sockets::SetNonBlocking(socket, true);
    bool connected = sockets::Connect(socket, address);
    if (!connected && sockets::LastError() == sockets::Error::WouldBlock) {
        for (int k = 0; k < kConnectSteps && !connected; ++k) {
            sockets::SocketGroup ready = sockets::SocketGroup::Of(socket), failed = ready;
            if (sockets::Select(nullptr, &ready, &failed, kConnectStep) == 0) continue;
            connected = ready.count == 1 && failed.count == 0;
            break;
        }
    }
    sockets::Close(socket);
    return connected;
}

// The player's name of each binding of the game server, as the plugin reads them: the
// binding's first pointer, the player record's name, no check of either.
std::string Names(std::uint8_t* count) {
    std::string names;
    *count = 0;
    const auto& bindings = g_gameServer->bindings;
    for (auto& node : bindings) {
        auto* binding = node.Get();
        auto* player = binding->player.Get();
        const char* name = player->name.data();
        std::size_t length = std::strlen(name);
        names.push_back(static_cast<char>(length + 1));
        names.append(name, length);
        names.push_back('\0');
        ++*count;
    }
    return names;
}

} // namespace

void SetAddress(std::string_view address) { Override() = address; }

bool IsCommunity(std::string_view address) {
    const std::size_t colon = address.find(':');
    if (colon != std::string_view::npos && str::ToInt(address.substr(colon + 1)) != kDefaultPort) return false;
    const std::string_view host = address.substr(0, colon);
    return std::ranges::any_of(kCommunityHosts, [host](std::string_view name) { return text::CompareIgnoringCase(host, name) == 0; });
}

std::vector<std::string> Choices() {
    std::vector<std::string> choices = {"", std::string(kCommunityMaster)};
    for (const std::string& address : {Chosen(), ::settings::GetString(::settings::kNetwork, "OtherMaster")})
        if (WrittenByHand(address) && std::ranges::find(choices, address) == choices.end()) choices.push_back(address);
    return choices;
}

int ChosenOf(const std::vector<std::string>& choices) {
    const std::string chosen = Setting();
    const auto found = std::ranges::find_if(choices, [&chosen](const std::string& choice) {
        return choice == chosen || (IsCommunity(choice) && IsCommunity(chosen));
    });
    return found == choices.end() ? 0 : static_cast<int>(found - choices.begin());
}

void Choose(std::string_view address) {
    g_inUse.reset();
    const std::string before = Setting();
    if (WrittenByHand(before) && before != address) ::settings::SetString(::settings::kNetwork, "OtherMaster", before);
    ::settings::SetString(::settings::kNetwork, "SecondMaster", std::string(address));
    ::settings::Save();
    Override().clear();
    g_check = {};
    g_search = {};
    StartLookUp();
}

void StartCheck(const std::string& official) {
    const std::vector<std::string> choices = Choices();
    std::vector<int> order = {ChosenOf(choices)};
    for (int k = 0; k < static_cast<int>(choices.size()); ++k)
        if (k != order.front()) order.push_back(k);
    std::promise<std::optional<Answering>> answer;
    g_check = answer.get_future();
    try {
        std::thread([choices, order, official, answer = std::move(answer)]() mutable {
            for (const int k : order) {
                Answering found{k, choices[k], {}};
                if (!found.address.Parse(choices[k].empty() ? official : choices[k], kDefaultPort) || !Connects(found.address)) continue;
                answer.set_value(std::move(found));
                return;
            }
            answer.set_value(std::nullopt);
        }).detach();
    } catch (const std::system_error&) {
        g_check = {};   // no thread: the chosen one stays
    }
}

bool TakeCheck() {
    if (!g_check.valid() || g_check.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
    const std::optional<Answering> found = g_check.get();
    if (!found || found->choice == ChosenOf(Choices())) return false;
    g_inUse = found->setting;
    g_search = {};
    if (!found->setting.empty()) g_search.address = found->address;
    return true;
}

bool Configured() { return !Setting().empty(); }

std::optional<NetAddress> Find() {
    StartLookUp();
    TakeAnswer(kWait);
    return g_search.address;
}

void CopyAnnouncement(sockets::Socket socket, const GameBuffer& sent) {
    TakeAnswer(std::chrono::milliseconds(0));
    if (!g_search.address) return;
    const std::int32_t length = sent.PositionOf(sent.high);
    std::uint8_t count;
    std::string names = Names(&count);
    std::string packet(reinterpret_cast<const char*>(sent.begin), static_cast<std::size_t>(length));
    packet.append(reinterpret_cast<const char*>(&kCopyMark), sizeof(kCopyMark));
    packet.push_back(static_cast<char>(count));
    packet += names;
    sockets::SendTo(socket, packet.data(), static_cast<int>(packet.size()), *g_search.address);
}

} // namespace net::second_master
