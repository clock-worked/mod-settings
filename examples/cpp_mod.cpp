// The smallest C++ plugin with settings. build.cmd builds it, so it stays correct.
#include <vise.hpp>

#include <mod_settings.hpp>

static vise::Host g_host{nullptr};
static mod_settings::Mod settings("cpp_example", "C++ Example");

static void say(const std::string& text) { g_host.log(VISE_LOG_INFO, ("cpp-example: " + text).c_str()); }

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    g_host = vise::Host(host);
    if (const auto status = vise::fill_info(info, "cpp-example", "1.0.0", "you"); status != VISE_OK)
        return status;
    settings.toggle("on", "Enabled", true, "Used at once.")
        .list("show", "Show as", {"Fraction", "Percentage"}, 1)
        // Read only here, when the game starts, so the page asks for a restart. Lowering it
        // loses something, so the page asks first.
        .number("places", "Saved places", 10, 1, 20, "", "Places above {value} are then deleted.")
        .needs_restart()
        .on_change([](std::string_view key, int value) { say(std::string(key) + " is now " + std::to_string(value)); });
    if (const auto status = settings.start(g_host); status != VISE_OK)
        return status;
    say("starts with " + std::to_string(settings.get("places")) + " places"); // from start() on: what the player chose
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {}
