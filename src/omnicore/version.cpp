#include <omnicore/version.h>

#include <clientversion.h>
#include <tinyformat.h>

#include <string>
#include <array>
#include <limits>

#ifdef HAVE_BUILD_INFO
#include <obj/build.h>
#endif

#ifdef OMNICORE_VERSION_STATUS
#    define OMNICORE_VERSION_SUFFIX STRINGIZE(OMNICORE_VERSION_STATUS)
#else
#    define OMNICORE_VERSION_SUFFIX ""
#endif

//! Name of client reported in the user aagent message.
const std::string OMNI_CLIENT_NAME("Omni");

bool IsSupportedOmniPeer(const std::string& userAgent)
{
    // VERSION already bounds this field; retain the limit for other callers.
    if (userAgent.size() > 256) {
        return false;
    }
    const std::string marker = OMNI_CLIENT_NAME + ":";
    const size_t start = userAgent.find(marker);
    if (start == std::string::npos) {
        return true; // XEP-Core and other unidentified Layer 1 peers.
    }
    if (userAgent.find(marker, start + marker.size()) != std::string::npos) {
        return false; // An identity must advertise exactly one version.
    }
    std::array<uint32_t, 4> version{{0, 0, 0, 0}};
    size_t pos = start + marker.size();
    size_t components = 0;
    while (components < version.size()) {
        if (pos == userAgent.size() || userAgent[pos] < '0' || userAgent[pos] > '9') {
            return false;
        }
        uint32_t value = 0;
        while (pos < userAgent.size() && userAgent[pos] >= '0' && userAgent[pos] <= '9') {
            const uint32_t digit = userAgent[pos++] - '0';
            if (value > (std::numeric_limits<uint32_t>::max() - digit) / 10) {
                return false;
            }
            value = value * 10 + digit;
        }
        version[components++] = value;
        if (pos == userAgent.size() || userAgent[pos] != '.') {
            break;
        }
        if (components == version.size()) {
            return false;
        }
        ++pos;
    }
    if (components < 3) {
        return false;
    }
    if (pos < userAgent.size() && userAgent[pos] != ')' && userAgent[pos] != ';' && userAgent[pos] != '/' && userAgent[pos] != ' ') {
        return false;
    }
    const std::array<uint32_t, 4> minimum{{MIN_OMNI_PEER_VERSION / 1000000, (MIN_OMNI_PEER_VERSION / 10000) % 100,
                                       (MIN_OMNI_PEER_VERSION / 100) % 100, MIN_OMNI_PEER_VERSION % 100}};
    return version >= minimum;
}

//! Returns formatted Omni Core version, e.g. "1.2.0" or "1.3.4.1"
const std::string OmniCoreVersion()
{
    if (OMNICORE_VERSION_BUILD) {
        return strprintf("%d.%d.%d.%d",
                OMNICORE_VERSION_MAJOR,
                OMNICORE_VERSION_MINOR,
                OMNICORE_VERSION_PATCH,
                OMNICORE_VERSION_BUILD);
    } else {
        return strprintf("%d.%d.%d",
                OMNICORE_VERSION_MAJOR,
                OMNICORE_VERSION_MINOR,
                OMNICORE_VERSION_PATCH);
    }
}

//! Returns formatted Xep Core version, e.g. "0.10", "0.9.3"
const std::string XepCoreVersion()
{
    if (CLIENT_VERSION_BUILD) {
        return strprintf("%d.%d.%d.%d",
                CLIENT_VERSION_MAJOR,
                CLIENT_VERSION_MINOR,
                CLIENT_VERSION_REVISION,
                CLIENT_VERSION_BUILD);
    } else {
        return strprintf("%d.%d.%d",
                CLIENT_VERSION_MAJOR,
                CLIENT_VERSION_MINOR,
                CLIENT_VERSION_REVISION);
    }
}
