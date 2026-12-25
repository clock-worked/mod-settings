// The smallest C++ plugin with settings. build.cmd builds it, so it stays correct.
#include <vise.hpp>

#include <mod_settings.hpp>

static vise::Host g_host{nullptr};
static mod_settings::Mod settings("cpp_example", "C++ Example");

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    g_host = vise::Host(host);
    if (const auto status = vise::fill_info(info, "cpp-example", "1.0.0", "you"); status != VISE_OK)
        return status;
    return settings.toggle("on", "Enabled", true, "Shown under the list when the row is highlighted.")
        .list("show", "Show as", {"Fraction", "Percentage"}, 1)
        .number("range", "Range", 5, 1, 10)
        .on_change([](std::string_view key, int value) {
            g_host.log(VISE_LOG_INFO, ("cpp-example: " + std::string(key) + " is now " + std::to_string(value)).c_str());
        })
        .start(g_host);
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {}
