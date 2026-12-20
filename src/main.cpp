/*
 * main.cpp
 *
 * Created on: Nov 10, 2022
 * Author: Abinaya Dhandapani
 */

#include "vr_update.hpp"

#include <boost/asio.hpp>
#include <boost/asio/error.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/posix/stream_descriptor.hpp>
#include <boost/asio/spawn.hpp>
#include <boost/asio/steady_timer.hpp>
#include <boost/container/flat_map.hpp>
#include <boost/container/flat_set.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>
#include <nlohmann/json.hpp>
#include <sdbusplus/asio/connection.hpp>
#include <sdbusplus/asio/object_server.hpp>
#include <sdbusplus/asio/property.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <map>

#define VR_PLATFORM_FILE ("/var/lib/vr-config/platform-vr.json")

using json = nlohmann::json;

using DbusVariant = uint32_t;

std::string bmcUpdaterService = "xyz.openbmc_project.Software.BMC.Updater";
std::string vrBundlePath = "/xyz/openbmc_project/software/vr_bundle_active";
constexpr auto bundleVersionInterface =
    "xyz.openbmc_project.Software.BundleVersion";

#define COMMAND_BOARD_ID ("/sbin/fw_printenv -n board_id")
#define COMMAND_BOARD_REV ("/sbin/fw_printenv -n board_rev")
#define BOARD_REV_LEN 32
#define COMMAND_LEN 3

static constexpr const char unsupportedBoardStatusMsg[] =
    "Unsupported board ID";

static constexpr const char vrBundlePlatformMismatchMsg[] =
    "VR bundle not supported on this platform";

/* SP5 Platform IDs */
#define ONYX_SLT 61   // 0x3D
#define ONYX_1 64     // 0x40
#define ONYX_2 65     // 0x41
#define ONYX_3 66     // 0x42
#define ONYX_FR4 82   // 0x52
#define QUARTZ_DAP 62 // 0x3E
#define QUARTZ_1 67   // 0x43
#define QUARTZ_2 68   // 0x44
#define QUARTZ_3 69   // 0x45
#define QUARTZ_FR4 81 // 0x51
#define RUBY_1 70     // 0x46
#define RUBY_2 71     // 0x47
#define RUBY_3 72     // 0x48
#define TITANITE_1 73 // 0x49
#define TITANITE_2 74 // 0x4A
#define TITANITE_3 75 // 0x4B
#define TITANITE_4 76 // 0x4C
#define TITANITE_5 77 // 0x4D
#define TITANITE_6 78 // 0x4E

/* SH5 Platform IDs */
#define SH5_1P_PWR 92     // 0x5C
#define SH5_1P_OEM 93     // 0x5D
#define SH5_1P_SLT 94     // 0x5E
#define SH5_2P_CABLED 108 // 0x6C
#define SH5_1P_OEM_P 109  // 0x6D
#define SH5_SIDLEY 95     // 0x5F
#define SH5_PARRY_PEAK 96 // 0x60

/* SP6 Platform IDs */
#define SHALE_64 89     // 0x59
#define SHALE_SLT 98    // 0x62
#define SHALE 101       // 0x65
#define SUNSTONE_DAP 97 // 0x61
#define CINNABAR 99     // 0x63
#define SUNSTONE 100    // 0x64

/* Turin Platform IDs */
#define CHALUPA 102   // 0x66
#define CHALUPA_1 110 // 0x6E
#define CHALUPA_2 111 // 0x6F
#define HUAMBO 103    // 0x67
#define GALENA 104    // 0x68
#define GALENA_1 112  // 0x70
#define GALENA_2 113  // 0x71
#define RECLUSE 105   // 0x69
#define PURICO 106    // 0x6A
#define PURICO_1 114  // 0x72
#define PURICO_2 115  // 0x73
#define VOLCANO 107   // 0x6B
#define VOLCANO_1 116 // 0x74
#define VOLCANO_2 117 // 0x75

/* Venice Platform IDs */
#define CONGO 128     // 0x80
#define CONGO_1 129   // 0x81
#define CONGO_2 134   // 0x86

#define MOROCCO 130   // 0x82
#define MOROCCO_1 131 // 0x83
#define MOROCCO_2 135 // 0x87
#define MALAWI 138    // 0x8A
#define MARRAKESH 176 // 0xB0

#define KENYA 132     // 0x84

#define NIGERIA 133   // 0x85

#define GHANA 142     // 0x8E

/*Venice SLT boards*/
#define SENEGAL_SLT 136 // 0x88
#define SAHARA 137      // 0x89
#define ZAMBIA 139      // 0x8B
#define ZIMBABWE 140    // 0x8C
#define ZANZIBAR 141    // 0x8D
#define ZAIRE 158       // 0x9E

/*SP8 Platform IDs */
#define EAGLE 159      // 0x9F
#define EAGLE_1 160    // 0xA0
#define EAGLE_2 161    // 0xA1
#define HORNBILL 165   // 0xA5
#define HORNBILL_1 166 // 0xA6
#define HORNBILL_2 167 // 0xA7
#define HORNBILL_3 168 // 0xA8
#define HORNBILL_4 169 // 0xA9
#define HORNBILL_5 170 // 0xAA
#define HORNBILL_6 171 // 0xAB
#define HORNBILL_7 172 // 0xAC
#define HORNBILL_8 173 // 0xAD

/*SP8 Venice SLT boards*/
#define ROBIN 174     // 0xAE
#define SANDPIPER 175 // 0xAF
#define PENGUIN 186   // 0xBA
#define PEACOCK 184   // 0xB8
#define PELICAN 185   // 0xB9
#define DUCK 162      // 0xA2
#define DUCK_1 163    // 0xA3
#define DUCK_2 164    // 0xA4

#define FALCON 177    // 0xB1
#define FALCON_1 178  // 0xB2
#define FALCON_2 179  // 0xB3
#define FALCON_3 180  // 0xB4

#define SEAGULL 181   // 0xB5
#define SEAGULL_1 182 // 0xB6
#define SEAGULL_2 183 // 0xB7

#define ARTHUR 187    // 0xBB
#define ARTHUR_1 188  // 0xBC
#define ARTHUR_2 189  // 0xBD
#define ARTHUR_3 190  // 0xBE
#define ARTHUR_4 191  // 0xBF
#define ARTHUR_5 192  // 0xC0

struct bundleInterfaceStruct
{
    std::vector<std::string> FirmwareID;
    std::vector<std::string> SlaveAddress;
    std::vector<std::string> PmbusAddress;
    std::vector<std::string> Processor;
    std::vector<std::string> Status;
    std::vector<std::string> Versions;
    std::vector<std::string> Checksum;
    std::vector<bool> UpdateStatus;
};

bundleInterfaceStruct bundleInterfaceObj;

int vrUpdate(std::string Model, uint16_t SlaveAddress, uint32_t Crc,
             uint32_t* Version, std::string Processor,
             std::string configFilePath, std::string UpdateType,
             bool* CrcMatched, bool* OtpLimitReached, std::string Revision,
             uint16_t PmbusAddress, std::vector<std::string>& configFilePathArr)
{
    int ret = FAILURE;

    bool rc = false;
    vr_update* vr_update_obj;

    vr_update_obj = vr_update::CreateVRFrameworkObject(
        Model, SlaveAddress, Crc, Processor, configFilePath, UpdateType,
        Revision, PmbusAddress, configFilePathArr);

    if (vr_update_obj != NULL)
    {
        rc = vr_update_obj->findBusNumber();

        if (rc != true)
        {
            ret = FAILURE;
            goto Clean;
        }

        rc = vr_update_obj->openI2cDevice();
        if (rc != true)
        {
            sd_journal_print(LOG_ERR, "Unable to Open I2c slave device\n");
            ret = FAILURE;
            goto Clean;
        }

        rc = vr_update_obj->crcCheckSum();
        if (rc != true)
        {
            *CrcMatched = vr_update_obj->CrcMatched;
            ret = FAILURE;
            goto Clean;
        }

        rc = vr_update_obj->isUpdatable();
        *Version = vr_update_obj->devVersion;

        if (rc != true)
        {
            *OtpLimitReached = vr_update_obj->OtpLimitReached;
            ret = FAILURE;
            goto Clean;
        }

        rc = vr_update_obj->UpdateFirmware();

        if (rc != true)
        {
            ret = FAILURE;
            goto Clean;
        }

        rc = vr_update_obj->ValidateFirmware();
        *Version = vr_update_obj->devVersion;

        rc = vr_update_obj->ReadbackVerify(rc);
        if (rc != true)
        {
            ret = FAILURE;
            goto Clean;
        }

        ret = SUCCESS;
    Clean:
        vr_update_obj->closeI2cDevice();
    }
    return ret;
}

template <typename T>
T getProperty(sdbusplus::bus::bus& bus, const char* service, const char* path,

              const char* interface, const char* propertyName)
{
    auto method = bus.new_method_call(service, path,
                                      "org.freedesktop.DBus.Properties", "Get");
    method.append(interface, propertyName);
    std::variant<T> value{};
    try
    {
        auto reply = bus.call(method);
        reply.read(value);
    }
    catch (const sdbusplus::exception::SdBusError& ex)
    {
        sd_journal_print(LOG_ERR, "GetProperty call failed \n");
    }
    return std::get<T>(value);
}

template <typename T>
static auto
    setProperty(sdbusplus::bus::bus& bus, const char* service, const char* path,

                const char* interface, const char* propertyName, const T& value)
{
    std::variant<T> data = value;

    try
    {
        auto method = bus.new_method_call(
            service, path, "org.freedesktop.DBus.Properties", "Set");
        method.append(interface, propertyName);
        method.append(data);
        auto reply = bus.call(method);
    }
    catch (const std::exception& e)
    {
        sd_journal_print(LOG_ERR, "Set property call failed\n");
        return;
    }
}

bool getBundleVersionInterface(sdbusplus::bus::bus& bus)
{
    std::vector<std::string> FirmwareID = getProperty<std::vector<std::string>>(
        bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
        bundleVersionInterface, "FirmwareID");

    std::vector<std::string> SlaveAddress =
        getProperty<std::vector<std::string>>(
            bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
            bundleVersionInterface, "SlaveAddress");

    std::vector<std::string> Processor = getProperty<std::vector<std::string>>(
        bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
        bundleVersionInterface, "Processor");

    std::vector<std::string> Versions = getProperty<std::vector<std::string>>(
        bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
        bundleVersionInterface, "Versions");

    std::vector<std::string> Status = getProperty<std::vector<std::string>>(
        bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
        bundleVersionInterface, "Status");

    std::vector<std::string> Checksum = getProperty<std::vector<std::string>>(
        bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
        bundleVersionInterface, "Checksum");

    if (FirmwareID.empty())
    {
        sd_journal_print(LOG_ERR,
                         "VR details are not available in dbus interface \n");
        return false;
    }
    else
    {
        bundleInterfaceObj.FirmwareID.assign(FirmwareID.begin(),
                                             FirmwareID.end());
        bundleInterfaceObj.SlaveAddress.assign(SlaveAddress.begin(),
                                               SlaveAddress.end());
        bundleInterfaceObj.Processor.assign(Processor.begin(), Processor.end());
        bundleInterfaceObj.Versions.assign(Versions.begin(), Versions.end());
        bundleInterfaceObj.Status.assign(Status.begin(), Status.end());
        bundleInterfaceObj.Checksum.assign(Checksum.begin(), Checksum.end());

        bundleInterfaceObj.UpdateStatus.assign(
            bundleInterfaceObj.SlaveAddress.size(), false);
        bundleInterfaceObj.PmbusAddress.assign(
            bundleInterfaceObj.SlaveAddress.size(), "Unknown");
        return true;
    }
}

void setBundleVersionInterface(sdbusplus::bus::bus& bus)
{
    setProperty<std::vector<std::string>>(
        bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
        bundleVersionInterface, "FirmwareID", bundleInterfaceObj.FirmwareID);

    setProperty<std::vector<std::string>>(
        bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
        bundleVersionInterface, "SlaveAddress",
        bundleInterfaceObj.SlaveAddress);

    setProperty<std::vector<std::string>>(
        bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
        bundleVersionInterface, "Processor", bundleInterfaceObj.Processor);

    setProperty<std::vector<std::string>>(
        bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
        bundleVersionInterface, "Versions", bundleInterfaceObj.Versions);

    setProperty<std::vector<std::string>>(
        bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
        bundleVersionInterface, "Status", bundleInterfaceObj.Status);

    setProperty<std::vector<std::string>>(
        bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
        bundleVersionInterface, "Checksum", bundleInterfaceObj.Checksum);
}

bool readBoardIdFromEnv(unsigned int& board_id)
{
    board_id = 0;
    FILE* pf = popen(COMMAND_BOARD_ID, "r");
    if (!pf)
    {
        return false;
    }

    char data[COMMAND_LEN];
    if (!fgets(data, COMMAND_LEN, pf))
    {
        pclose(pf);
        return false;
    }
    pclose(pf);

    std::stringstream ss;
    ss << std::hex << std::string(data);
    ss >> board_id;
    return true;
}

bool getPlatformNameFromBoardId(unsigned int board_id,
                                std::string& platformName)
{
    platformName.clear();
    if ((board_id == ONYX_1) || (board_id == ONYX_2) || (board_id == ONYX_3) ||
        (board_id == ONYX_FR4) || (board_id == ONYX_SLT))
    {
        platformName = "Onyx";
    }
    else if ((board_id == QUARTZ_DAP) || (board_id == QUARTZ_1) ||
             (board_id == QUARTZ_2) || (board_id == QUARTZ_3) ||
             (board_id == QUARTZ_FR4))
    {
        platformName = "Quartz";
    }
    else if ((board_id == RUBY_1) || (board_id == RUBY_2) ||
             (board_id == RUBY_3))
    {
        platformName = "Ruby";
    }
    else if ((board_id == TITANITE_1) || (board_id == TITANITE_2) ||
             (board_id == TITANITE_3) || (board_id == TITANITE_4) ||
             (board_id == TITANITE_5) || (board_id == TITANITE_6))
    {
        platformName = "Titanite";
    }
    else if ((board_id == SHALE_64) || (board_id == SHALE_SLT) ||
             (board_id == SHALE))
    {
        platformName = "Shale";
    }
    else if (board_id == CINNABAR)
    {
        platformName = "Cinnabar";
    }
    else if ((board_id == SUNSTONE) || (board_id == SUNSTONE_DAP))
    {
        platformName = "Sunstone";
    }
    else if ((board_id == CHALUPA) || (board_id == CHALUPA_1) ||
             (board_id == CHALUPA_2))
    {
        platformName = "Chalupa";
    }
    else if (board_id == HUAMBO)
    {
        platformName = "Huambo";
    }
    else if ((board_id == GALENA) || (board_id == GALENA_1) ||
             (board_id == GALENA_2))
    {
        platformName = "Galena";
    }
    else if (board_id == RECLUSE)
    {
        platformName = "Recluse";
    }
    else if ((board_id == PURICO) || (board_id == PURICO_1) ||
             (board_id == PURICO_2))
    {
        platformName = "Purico";
    }
    else if ((board_id == VOLCANO) || (board_id == VOLCANO_1) ||
             (board_id == VOLCANO_2))
    {
        platformName = "Volcano";
    }
    else if ((board_id == SH5_1P_PWR) || (board_id == SH5_1P_OEM) ||
             (board_id == SH5_1P_SLT) || (board_id == SH5_1P_OEM_P) ||
             (board_id == SH5_2P_CABLED))
    {
        platformName = "SH5";
    }
    else if ((board_id == CONGO) || (board_id == CONGO_1) ||
             (board_id == CONGO_2) || (board_id == SENEGAL_SLT) ||
             (board_id == ZAMBIA) || (board_id == ZIMBABWE) ||
             (board_id == ZANZIBAR) || (board_id == SAHARA) ||
             (board_id == ZAIRE))
    {
        platformName = "Congo";
    }
    else if ((board_id == MOROCCO) || (board_id == MOROCCO_1) ||
             (board_id == MOROCCO_2) || (board_id == MALAWI) ||
             (board_id == MARRAKESH))
    {
        platformName = "Morocco";
    }
    else if (board_id == KENYA)
    {
        platformName = "Kenya";
    }
    else if (board_id == NIGERIA)
    {
        platformName = "Nigeria";
    }
    else if (board_id == GHANA)
    {
        platformName = "Ghana";
    }
    else if ((board_id == EAGLE) || (board_id == EAGLE_1) ||
             (board_id == EAGLE_2) || (board_id == ROBIN) ||
             (board_id == SANDPIPER) || (board_id == PENGUIN) ||
             (board_id == PEACOCK) || (board_id == PELICAN))
    {
        platformName = "Eagle";
    }
    else if ((board_id == HORNBILL) || (board_id == HORNBILL_1) ||
             (board_id == HORNBILL_2) || (board_id == HORNBILL_3) ||
             (board_id == HORNBILL_4) || (board_id == HORNBILL_5) ||
             (board_id == HORNBILL_6) || (board_id == HORNBILL_7) ||
             (board_id == HORNBILL_8) || (board_id == DUCK) ||
             (board_id == DUCK_1) || (board_id == DUCK_2))
    {
        platformName = "Hornbill";
    }
    else if ((board_id == FALCON) || (board_id == FALCON_1) ||
             (board_id == FALCON_2) || (board_id == FALCON_3))
    {
        platformName = "Falcon";
    }
    else if ((board_id == SEAGULL) || (board_id == SEAGULL_1) ||
             (board_id == SEAGULL_2))
    {
        platformName = "Seagull";
    }
    else if ((board_id == ARTHUR) || (board_id == ARTHUR_1) ||
             (board_id == ARTHUR_2) || (board_id == ARTHUR_3) ||
             (board_id == ARTHUR_4) || (board_id == ARTHUR_5))
    {
        platformName = "Arthur";
    }


    if (platformName.empty())
    {
        return false;
    }
    return true;
}

void publishVrBundleStatusMessage(sdbusplus::bus::bus& bus, const char* message)
{
    const std::string msg(message);
    for (auto& status : bundleInterfaceObj.Status)
    {
        status = msg;
    }

    if (!bundleInterfaceObj.Status.empty())
    {
        setProperty<std::vector<std::string>>(
            bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
            bundleVersionInterface, "Status", bundleInterfaceObj.Status);
    }
}

void publishUnsupportedBoardStatus(sdbusplus::bus::bus& bus)
{
    publishVrBundleStatusMessage(bus, unsupportedBoardStatusMsg);
}

bool PlatformIDValidation(std::string BoardName)
{
    unsigned int board_id = 0;
    if (!readBoardIdFromEnv(board_id))
    {
        sd_journal_print(LOG_ERR,
                         "Failed to read board_id from U-Boot environment\n");
        return false;
    }

    std::string platformName;
    if (!getPlatformNameFromBoardId(board_id, platformName))
    {
        sd_journal_print(LOG_ERR, "Unsupported board ID: 0x%x\n", board_id);
        return false;
    }

    sd_journal_print(LOG_DEBUG, "Board ID: 0x%x maps to platform %s\n",
                     board_id, platformName.c_str());

    if ((strcasecmp(BoardName.c_str(), platformName.c_str())) != SUCCESS)
    {
        sd_journal_print(
            LOG_ERR,
            "The board name from config file does not match with the platform "
            "Skipping the update\n");
        return false;
    }
    return true;
}

inline void trim(std::string& str)
{
    str.erase(str.begin(),
              std::find_if(str.begin(), str.end(),
                           [](unsigned char ch) { return !std::isspace(ch); }));
    str.erase(std::find_if(str.rbegin(), str.rend(),
                           [](unsigned char ch) { return !std::isspace(ch); })
                  .base(),
              str.end());
}

static bool parseHexU16(const std::string& str, uint16_t& out,
                        const char* fieldName)
{
    if (str.empty())
    {
        sd_journal_print(LOG_ERR, "VR bundle: empty %s", fieldName);
        return false;
    }
    try
    {
        unsigned long val = std::stoul(str, nullptr, BASE_16);
        out = static_cast<uint16_t>(val);
        return true;
    }
    catch (const std::exception& e)
    {
        sd_journal_print(LOG_ERR, "VR bundle: invalid hex in %s '%s': %s",
                         fieldName, str.c_str(), e.what());
        return false;
    }
}

static bool parseHexU32(const std::string& str, uint32_t& out,
                        const char* fieldName)
{
    if (str.empty())
    {
        sd_journal_print(LOG_ERR, "VR bundle: empty %s", fieldName);
        return false;
    }
    try
    {
        out = static_cast<uint32_t>(std::stoul(str, nullptr, BASE_16));
        return true;
    }
    catch (const std::exception& e)
    {
        sd_journal_print(LOG_ERR, "VR bundle: invalid hex in %s '%s': %s",
                         fieldName, str.c_str(), e.what());
        return false;
    }
}

static bool readBoardRevFromEnv(std::string& boardRev)
{
    boardRev.clear();
    FILE* pf = popen(COMMAND_BOARD_REV, "r");
    if (!pf)
    {
        return false;
    }

    char data[BOARD_REV_LEN];
    if (!fgets(data, BOARD_REV_LEN, pf))
    {
        pclose(pf);
        return false;
    }
    pclose(pf);

    boardRev = data;
    trim(boardRev);
    return !boardRev.empty();
}

// Normalizes "0x0A", " 0a\n" and "0A" to the same value for comparison.
static std::string normalizeHexRevision(std::string value)
{
    trim(value);
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) {
                       return static_cast<char>(std::tolower(c));
                   });
    if (value.rfind("0x", 0) == 0)
    {
        value.erase(0, 2);
    }
    return value;
}

// Compares BoardRevision in vrbundle.json with the board_rev of this BMC.
// A bundle without BoardRevision is accepted so that bundles already in the
// field keep working. Returns false when the VR update must be aborted.
static bool validateBundleBoardRevision(sdbusplus::bus::bus& bus,
                                        const json& data)
{
    std::vector<std::string> bundleRevs;

    if (data.contains("BoardRevision"))
    {
        if (!data["BoardRevision"].is_string())
        {
            sd_journal_print(LOG_ERR,
                             "VR bundle: BoardRevision is not a string. "
                             "Update aborted\n");
            return false;
        }
        bundleRevs.push_back(data["BoardRevision"].get<std::string>());
    }

    if (data.contains("VR") && data["VR"].is_array())
    {
        for (const auto& record : data["VR"])
        {
            if (!record.contains("BoardRevision"))
            {
                continue;
            }
            if (!record["BoardRevision"].is_string())
            {
                sd_journal_print(LOG_ERR,
                                 "VR bundle: BoardRevision is not a string. "
                                 "Update aborted\n");
                return false;
            }
            bundleRevs.push_back(record["BoardRevision"].get<std::string>());
        }
    }

    if (bundleRevs.empty())
    {
        sd_journal_print(LOG_WARNING,
                         "VR bundle has no BoardRevision; skipping the board "
                         "revision check\n");
        return true;
    }

    std::string boardRev;
    if (!readBoardRevFromEnv(boardRev))
    {
        sd_journal_print(LOG_ERR,
                         "Failed to read board_rev from U-Boot environment. "
                         "Update aborted\n");
        return false;
    }

    for (const auto& bundleRev : bundleRevs)
    {
        if (normalizeHexRevision(bundleRev) != normalizeHexRevision(boardRev))
        {
            sd_journal_print(LOG_ERR,
                             "VR bundle BoardRevision %s does not match "
                             "board_rev %s. Update aborted\n",
                             bundleRev.c_str(), boardRev.c_str());
            publishVrBundleStatusMessage(bus, vrBundlePlatformMismatchMsg);
            return false;
        }
    }

    sd_journal_print(LOG_INFO, "VR bundle BoardRevision %s matches board_rev\n",
                     bundleRevs.front().c_str());
    return true;
}

int main(int argc, char* argv[])
{
    int ret = FAILURE;
    int rc = SUCCESS;
    uint16_t SlaveAddress;
    uint16_t PmbusAddress = 0;
    std::string BoardName;
    uint32_t Crc;
    uint32_t deviceVersion = 0;
    std::string version;
    std::string UpdateType;
    std::string Revision;
    std::string configFilePath;
    std::vector<std::string> configFilePathArr;
    std::string Processor;
    std::string Model;
    std::string CrcConfig;
    std::string SlaveAddr;
    std::string PmbusAddr;

    sdbusplus::bus::bus bus = sdbusplus::bus::new_default();

    if (argc < INDEX_2)
    {
        sd_journal_print(LOG_ERR, "Invalid Number of Command line Arguments\n");
        rc = FAILURE;
    }
    else
    {
        std::string filePath = argv[INDEX_1];
        std::string vrBundleJsonFile = filePath + "/vrbundle.json";

        if (!(std::filesystem::exists(VR_PLATFORM_FILE)))
        {
            // Copy platfom specific VR config file
            std::string command =
                "/usr/sbin/vr-config-info install_vr_platform_config";

            int ret = system(command.c_str());

            if (ret != SUCCESS)
            {
                sd_journal_print(LOG_ERR,
                                 "Copying vr-platform-config file failed\n");
                return FAILURE;
            }

            if (!std::filesystem::exists(VR_PLATFORM_FILE))
            {
                sd_journal_print(
                    LOG_ERR,
                    "Platform VR config missing (unsupported board_id)\n");
                return FAILURE;
            }
        }

        if (std::filesystem::exists(PATCH_VERSION_FILE))
        {
            std::filesystem::remove(PATCH_VERSION_FILE);
        }

        std::ofstream patchFile;
        patchFile.open(PATCH_VERSION_FILE, std::ios::app);
        patchFile
            << "#SlaveAddress,BusNUmber,VersionBeforeUpdate,VersionAfterUpdate"
            << std::endl;
        patchFile.close();

        if (getBundleVersionInterface(bus) == false)
        {
            if (std::filesystem::exists(VR_PLATFORM_FILE))
            {
                std::ifstream json_file(VR_PLATFORM_FILE);
                json data;
                json_file >> data;

                for (json record : data["VRConfigs"])
                {
                    bundleInterfaceObj.SlaveAddress.push_back(
                        record["SlaveAddress"]);
                    bundleInterfaceObj.FirmwareID.push_back(record["VrName"]);
                    bundleInterfaceObj.Processor.push_back(record["Processor"]);
                    bundleInterfaceObj.Versions.push_back("Unknown");
                    bundleInterfaceObj.Status.push_back("Unknown");
                    bundleInterfaceObj.Checksum.push_back("Unknown");
                    bundleInterfaceObj.UpdateStatus.push_back(false);

                    if (record.contains("PmbusAddress"))
                    {
                        bundleInterfaceObj.PmbusAddress.push_back(
                            record["PmbusAddress"]);
                    }
                    else
                    {
                        bundleInterfaceObj.PmbusAddress.push_back("Unknown");
                    }
                }
                setBundleVersionInterface(bus);
            }
        }

        unsigned int boardIdCheck = 0;
        std::string platformNameCheck;
        if (!readBoardIdFromEnv(boardIdCheck) ||
            !getPlatformNameFromBoardId(boardIdCheck, platformNameCheck))
        {
            sd_journal_print(LOG_ERR,
                             "Unsupported board ID (0x%x): VR update "
                             "aborted\n",
                             boardIdCheck);
            publishUnsupportedBoardStatus(bus);
            return FAILURE;
        }

        if (std::filesystem::exists(vrBundleJsonFile))
        {
            std::ifstream json_file(vrBundleJsonFile);
            json data;
            json_file >> data;

            if (!validateBundleBoardRevision(bus, data))
            {
                return FAILURE;
            }

            for (json mismatchRecord : data["VR"])
            {
                if (!mismatchRecord.contains("BoardName"))
                {
                    sd_journal_print(
                        LOG_ERR,
                        "Json file doesnt have BoardName details. Update "
                        "aborted\n");
                    return FAILURE;
                }

                std::string bundleBoardName = mismatchRecord["BoardName"];
                if ((strcasecmp(bundleBoardName.c_str(),
                                platformNameCheck.c_str())) != SUCCESS)
                {
                    sd_journal_print(
                        LOG_ERR,
                        "VR bundle platform mismatch: BMC platform %s "
                        "(board_id 0x%x), bundle targets %s\n",
                        platformNameCheck.c_str(), boardIdCheck,
                        bundleBoardName.c_str());
                    publishVrBundleStatusMessage(bus,
                                                 vrBundlePlatformMismatchMsg);
                    return FAILURE;
                }
            }

            // iterate over the array of VR's
            for (json record : data["VR"])
            {
                PmbusAddress = 0;
                configFilePathArr.clear();
                deviceVersion = 0;

                if (record.contains("ModelNumber"))
                {
                    Model = record["ModelNumber"];
                }
                else
                {
                    sd_journal_print(
                        LOG_ERR,
                        "Json file doesnt have model number. Update aborted\n");
                    return FAILURE;
                }

                if (record.contains("SlaveAddress") &&
                    record["SlaveAddress"].is_string())
                {
                    SlaveAddr = record["SlaveAddress"];

                    if (!parseHexU16(SlaveAddr, SlaveAddress, "SlaveAddress"))
                    {
                        return FAILURE;
                    }
                    bool addressFound = false;
                    if (std::filesystem::exists(VR_PLATFORM_FILE))
                    {
                        std::ifstream vr_json_file(VR_PLATFORM_FILE);
                        nlohmann::json vr_data;
                        vr_json_file >> vr_data;

                        for (nlohmann::json platform_record :
                             vr_data["VRConfigs"])
                        {
                            std::string PlatformSlaveAddr =
                                platform_record["SlaveAddress"];
                            uint16_t PlatformSlaveAddress = 0;
                            uint16_t PlatformPmbusAddress = 0;

                            if (!platform_record["SlaveAddress"].is_string() ||
                                !parseHexU16(PlatformSlaveAddr,
                                             PlatformSlaveAddress,
                                             "Platform SlaveAddress"))
                            {
                                continue;
                            }

                            if (platform_record.contains("PmbusAddress"))
                            {
                                std::string PmbusAddr =
                                    platform_record["PmbusAddress"];
                                if (!platform_record["PmbusAddress"]
                                         .is_string() ||
                                    !parseHexU16(PmbusAddr,
                                                 PlatformPmbusAddress,
                                                 "PmbusAddress"))
                                {
                                    continue;
                                }
                            }

                            bool processorMatches = true;
                            if (record.contains("Processor") &&
                                record["Processor"].is_string() &&
                                platform_record.contains("Processor") &&
                                platform_record["Processor"].is_string())
                            {
                                processorMatches =
                                    record["Processor"].get<std::string>() ==
                                    platform_record["Processor"]
                                        .get<std::string>();
                            }

                            if (processorMatches &&
                                (PlatformSlaveAddress == SlaveAddress ||
                                 (PlatformPmbusAddress != 0 &&
                                  PlatformPmbusAddress == SlaveAddress)))
                            {
                                PmbusAddress = PlatformPmbusAddress;
                                SlaveAddress = PlatformSlaveAddress;
                                addressFound = true;
                                break;
                            }
                        }
                    }

                    if (!addressFound)
                    {
                        sd_journal_print(
                            LOG_ERR,
                            "VR update failed: I2C address %s in "
                            "vrbundle.json is not a correct address for "
                            "this platform. Update aborted\n",
                            SlaveAddr.c_str());
                        return FAILURE;
                    }
                }
                else
                {
                    sd_journal_print(
                        LOG_ERR,
                        "Json file doesnt have slave address. Update aborted\n");
                    return FAILURE;
                }

                if (record.contains("CRC") && record["CRC"].is_string())
                {
                    CrcConfig = record["CRC"];
                    if (!parseHexU32(CrcConfig, Crc, "CRC"))
                    {
                        return FAILURE;
                    }
                }

                if (record.contains("Processor"))
                {
                    Processor = record["Processor"];
                }
                else
                {
                    sd_journal_print(
                        LOG_ERR,
                        "Json file doesnt have Processor details. Update aborted\n");
                    return FAILURE;
                }

                if (record.contains("BoardName"))
                {
                    BoardName = record["BoardName"];
                }
                else
                {
                    sd_journal_print(
                        LOG_ERR,
                        "Json file doesnt have BoadrdName details. Update aborted\n");
                    return FAILURE;
                }

                if (record.contains("ConfigFile"))
                {
                    std::string configFileName = record["ConfigFile"];
                    configFilePath = filePath + '/' + configFileName;
                }
                else
                {
                    sd_journal_print(
                        LOG_ERR,
                        "Json file doesnt have ConfigFile details. Update aborted\n");
                    return FAILURE;
                }

                if (record.contains("ConfigFile"))
                {
                    std::string configFileName = record["ConfigFile"];
                    // Check if the ConfigFile contains multiple file names
                    if (configFileName.find(',') != std::string::npos)
                    {
                        std::string fileName;
                        std::stringstream ss(configFileName);

                        while (std::getline(ss, fileName, ','))
                        {
                            trim(fileName);
                            configFilePathArr.push_back(
                                filePath + '/' + fileName);
                        }
                    }
                    else
                    {
                        configFilePath = filePath + '/' + configFileName;
                    }
                }
                else
                {
                    sd_journal_print(
                        LOG_ERR,
                        "Json file doesnt have ConfigFile details. Update aborted\n");
                    return FAILURE;
                }

                if (record.contains("Version"))
                {
                    version = record["Version"];
                }

                if (record.contains("UpdateType"))
                {
                    UpdateType = record["UpdateType"];
                }
                else
                {
                    sd_journal_print(
                        LOG_ERR,
                        "Json file doesnt have UpdateType details. Update aborted\n");
                    return FAILURE;
                }

                if (record.contains("Revision"))
                {
                    Revision = record["Revision"];
                }
                else
                {
                    Revision = "None";
                }

                bool CrcMatched = false;
                bool OtpLimitReached = false;

                if (PlatformIDValidation(BoardName) == false)
                {
                    publishVrBundleStatusMessage(bus,
                                                 vrBundlePlatformMismatchMsg);
                    return FAILURE;
                }

                sd_journal_print(LOG_INFO,
                                 "Updating %s VR for the Slave Address = 0x%x",
                                 Processor.c_str(), SlaveAddress);

                ret = vrUpdate(Model, SlaveAddress, Crc, &deviceVersion,
                               Processor, configFilePath, UpdateType,
                               &CrcMatched, &OtpLimitReached, Revision,
                               PmbusAddress, configFilePathArr);

                if (ret != SUCCESS && CrcMatched == false &&
                    OtpLimitReached == false)
                {
                    rc = FAILURE;
                }

                if (ret == SUCCESS)
                {
                    sd_journal_print(
                        LOG_INFO,
                        "VR update completed for %s at slave address 0x%x.",
                        Processor.c_str(), SlaveAddress);
                }

                else if (CrcMatched == true)
                {
                    sd_journal_print(
                        LOG_INFO,
                        "VR already up to date for %s at slave address 0x%x.",
                        Processor.c_str(), SlaveAddress);
                }

                else if (OtpLimitReached == true)
                {
                    sd_journal_print(
                        LOG_INFO,
                        "VR update skipped because OTP is full for %s at "
                        "slave address 0x%x.",
                        Processor.c_str(), SlaveAddress);
                }

                for (int i = 0; i < bundleInterfaceObj.SlaveAddress.size(); i++)
                {
                    std::string BundleSlaveAddr =
                        bundleInterfaceObj.SlaveAddress[i];
                    uint16_t BundleSlaveAddress = 0;
                    if (!parseHexU16(BundleSlaveAddr, BundleSlaveAddress,
                                     "Bundle SlaveAddress"))
                    {
                        continue;
                    }
                    bool addressMatched =
                        (BundleSlaveAddress == SlaveAddress) ||
                        (BundleSlaveAddress == PmbusAddress);
                    if (addressMatched &&
                        (bundleInterfaceObj.UpdateStatus[i] == false))
                    {
                        if (strcasecmp(bundleInterfaceObj.Processor[i].c_str(),
                                       Processor.c_str()) == SUCCESS)
                        {
                            if (deviceVersion != 0)
                            {
                                std::string hexVersion =
                                    std::format("{:08X}", deviceVersion);
                                bundleInterfaceObj.Versions[i] =
                                    "0x" + hexVersion;
                            }
                            else
                            {
                                bundleInterfaceObj.Versions[i] = version;
                            }
                            if (ret == SUCCESS)
                            {
                                bundleInterfaceObj.Checksum[i] = CrcConfig;
                                bundleInterfaceObj.Status[i] =
                                    "Update Completed";
                            }
                            else
                            {
                                if (CrcMatched == true)
                                {
                                    bundleInterfaceObj.Checksum[i] = CrcConfig;
                                    bundleInterfaceObj.Status[i] =
                                        "Already UpToDate";
                                }
                                else if (OtpLimitReached == true)
                                {
                                    bundleInterfaceObj.Status[i] =
                                        "Skipped due to full";
                                }
                                else
                                {
                                    bundleInterfaceObj.Status[i] =
                                        "Update Failed";
                                    rc = FAILURE;
                                }
                            }
                            bundleInterfaceObj.UpdateStatus[i] = true;
                        }
                    }
                }
            }
            setProperty<std::vector<std::string>>(
                bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
                bundleVersionInterface, "Versions",
                bundleInterfaceObj.Versions);

            setProperty<std::vector<std::string>>(
                bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
                bundleVersionInterface, "Status", bundleInterfaceObj.Status);

            setProperty<std::vector<std::string>>(
                bus, bmcUpdaterService.c_str(), vrBundlePath.c_str(),
                bundleVersionInterface, "Checksum",
                bundleInterfaceObj.Checksum);

            sd_journal_print(
                LOG_INFO,
                "********SYSTEM SHOULD BE AC CYCLED TO ACTIAVTE THE SUCCESSFULLY UPGRADED FIRMWARES********");
        }
        else
        {
            sd_journal_print(
                LOG_ERR, "VR bundle json file doesn't exist. Update failed\n");
            rc = FAILURE;
        }
    }
    return rc;
}
