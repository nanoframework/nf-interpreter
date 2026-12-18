//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include "targetHAL_ConfigStorage.h"
#include <errno.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <esp_vfs.h>
#include <esp_littlefs.h>

// this one is following the the same "drive letter" as the HAL Windows Storage INTERNAL_DRIVE0_LETTER
#define NANO_LITTLEFS_BASE_PATH   "/I"
#define NANO_LITTLEFS_CONFIG_NAME "con_"
#define NANO_LITTLEFS_TEMP_PREFIX ".tmp_"

static const char *TAG = "Config";
static atomic_uint_least32_t s_temporaryFileIndex = 0;

typedef enum ConfigIoType
{
    ConfigIoType_Read,
    ConfigIoType_Write,
    ConfigIoType_GetSize,
    ConfigIoType_Append,
} ConfigIoType;

static bool IsTemporaryConfigFile(const char *name)
{
    const char *cursor = name;

    if (strncmp(cursor, NANO_LITTLEFS_TEMP_PREFIX, sizeof(NANO_LITTLEFS_TEMP_PREFIX) - 1) != 0)
    {
        return false;
    }

    cursor += sizeof(NANO_LITTLEFS_TEMP_PREFIX) - 1;
    for (int field = 0; field < 3; field++)
    {
        int digits = 0;
        while (*cursor >= '0' && *cursor <= '9')
        {
            digits++;
            cursor++;
        }

        if (digits == 0 || digits > 10 || (field < 2 && *cursor++ != '_'))
        {
            return false;
        }
    }

    return *cursor == '\0';
}

static void RemoveTemporaryConfigFiles(void)
{
    DIR *dir = opendir(NANO_LITTLEFS_BASE_PATH);
    if (dir == NULL)
    {
        ESP_LOGE(TAG, "NANO: Failed to open config directory for temporary file cleanup");
        return;
    }

    struct dirent *entry;
    for (;;)
    {
        errno = 0;
        entry = readdir(dir);
        if (entry == NULL)
        {
            if (errno != 0)
            {
                ESP_LOGE(TAG, "NANO: Failed to read config directory during temporary file cleanup");
            }
            break;
        }

        if (IsTemporaryConfigFile(entry->d_name))
        {
            char fileName[sizeof(NANO_LITTLEFS_BASE_PATH) + sizeof(NANO_LITTLEFS_TEMP_PREFIX) + 32];
            int length = snprintf(fileName, sizeof(fileName), NANO_LITTLEFS_BASE_PATH "/%s", entry->d_name);
            if (length < 0 || (size_t)length >= sizeof(fileName))
            {
                ESP_LOGE(TAG, "NANO: Temporary config file name is too long");
            }
            else if (unlink(fileName) != 0 && errno != ENOENT)
            {
                ESP_LOGE(TAG, "NANO: Failed to remove temporary config file (%s)", fileName);
            }
        }
    }

    if (closedir(dir) != 0)
    {
        ESP_LOGE(TAG, "NANO: Failed to close config directory after temporary file cleanup");
    }
}

// Initialise SPIFFS
void ConfigStorage_Initialise()
{
    esp_err_t ret;

    esp_vfs_littlefs_conf_t conf = {
        .base_path = NANO_LITTLEFS_BASE_PATH,
        .partition_label = LITTLEFS_PARTITION_LABEL,
        .format_if_mount_failed = true,
        .dont_mount = false};

    ret = esp_vfs_littlefs_register(&conf);

    if (ret == ESP_OK)
    {
        // A newly mounted filesystem has no active configuration writers.
        RemoveTemporaryConfigFiles();
    }
    else
    {
        if (ret == ESP_FAIL)
        {
            ESP_LOGE(TAG, "NANO: Failed to mount or format littlefs file system");
        }
        else if (ret == ESP_ERR_NOT_FOUND)
        {
            ESP_LOGE(TAG, "NANO: Failed to find littlefs partition");
        }
        else
        {
            // If not already running then report error (happens on soft reboot for debug)
            if (ret != ESP_ERR_INVALID_STATE)
            {
                ESP_LOGE(TAG, "NANO: Failed to initialize littlefs (%s)", esp_err_to_name(ret));
            }
        }
    }

    size_t total = 0, used = 0;
    ret = esp_littlefs_info(LITTLEFS_PARTITION_LABEL, &total, &used);

    if (ret == ESP_OK)
    {
        ESP_LOGI(TAG, "NANO: littlefs partition size: total: %d, used: %d", total, used);
    }
}

//  Create config name in NVS from option/index
//  return name in configName
//
//  Return filename in format "/I/conf_MMMM_N"
//  MMMM it's the marker
//  N it's the config block index
void ConfigStorage_GetConfigFileName(
    DeviceConfigurationOption configuration,
    uint32_t configurationIndex,
    char *configName)
{
    // buffer for config index
    // this is only working for single digit indexes
    // it's assumed that this validation has occurred in the caller
    char configIndexAsString[2] = {0};

    // config index to string
    itoa(configurationIndex, configIndexAsString, 10);

    // Add filesystem name
    strcat(configName, NANO_LITTLEFS_BASE_PATH);

    // separator
    strcat(configName, "/");

    // Add base name
    strcat(configName, NANO_LITTLEFS_CONFIG_NAME);

    // add configuration code
    switch (configuration)
    {
        case DeviceConfigurationOption_Network:
            strcat(configName, (const char *)c_MARKER_CONFIGURATION_NETWORK_V1);
            break;

        case DeviceConfigurationOption_Wireless80211Network:
            strcat(configName, (const char *)c_MARKER_CONFIGURATION_WIRELESS80211_V1);
            break;

        case DeviceConfigurationOption_WirelessNetworkAP:
            strcat(configName, (const char *)c_MARKER_CONFIGURATION_WIRELESS_AP_V1);
            break;

        case DeviceConfigurationOption_X509CaRootBundle:
            strcat(configName, (const char *)c_MARKER_CONFIGURATION_X509CAROOTBUNDLE_V1);
            break;

        case DeviceConfigurationOption_X509DeviceCertificates:
            strcat(configName, (const char *)c_MARKER_CONFIGURATION_X509DEVICECERTIFICATE_V1);
            break;

        default:
            // unknown device configuration
            // shouldn't EVER EVER get here
            ASSERT(false);
            break;
    }

    // separator
    strcat(configName, "_");

    // add configuration INDEX
    strcat(configName, configIndexAsString);

    // add ".sys" extension
    strcat(configName, ".sys");
}

//
//  ConfigStorage_OpenFile -
//
//  Open file for configuration / index
//  For the case of NVS we just open the NVS partition, save file details, handle
//
// Parameters:-
//   configuration      : Type of configuration block to open
//   configurationIndex : Index of type to open
//   isWrite            : flag to signal writting to the file
//   isAppend           : flag to signal appending to the file
//
// Return :handle
//
FILE *ConfigStorage_OpenFile(
    DeviceConfigurationOption configuration,
    uint32_t configurationIndex,
    bool isWrite,
    bool isAppend)
{
    // buffer for file name
    // add extra position for terminator
    char fileName[CONFIG_LITTLEFS_OBJ_NAME_LEN + 1] = {0};

    ConfigStorage_GetConfigFileName(configuration, configurationIndex, fileName);

    // Open SPIFFS config storage
    FILE *file = fopen(fileName, isWrite ? (isAppend ? "a" : "w") : "r");

    if (file != NULL)
    {
        return file;
    }

    ESP_LOGE(TAG, "NANO: Failed to open file (%s)", fileName);

    return NULL;
}

bool ConfigStorage_StoreFileAtomic(
    DeviceConfigurationOption configuration,
    uint32_t configurationIndex,
    uint8_t *pData,
    size_t writeSize)
{
    char fileName[CONFIG_LITTLEFS_OBJ_NAME_LEN + 1] = {0};
    char temporaryFileName[48];
    int fileDescriptor;
    FILE *file;
    bool result;

    ConfigStorage_GetConfigFileName(configuration, configurationIndex, fileName);

    for (;;)
    {
        uint32_t temporaryIndex = atomic_fetch_add_explicit(&s_temporaryFileIndex, 1, memory_order_relaxed);
        int nameLength = snprintf(
            temporaryFileName,
            sizeof(temporaryFileName),
            NANO_LITTLEFS_BASE_PATH "/" NANO_LITTLEFS_TEMP_PREFIX "%u_%u_%u",
            (unsigned int)configuration,
            (unsigned int)configurationIndex,
            (unsigned int)temporaryIndex);

        if (nameLength < 0 || (size_t)nameLength >= sizeof(temporaryFileName))
        {
            return false;
        }

        fileDescriptor = open(temporaryFileName, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fileDescriptor >= 0)
        {
            break;
        }

        if (errno != EEXIST)
        {
            ESP_LOGE(TAG, "NANO: Failed to create temporary config file (%s)", temporaryFileName);
            return false;
        }
    }

    file = fdopen(fileDescriptor, "wb");
    if (file == NULL)
    {
        close(fileDescriptor);
        unlink(temporaryFileName);
        ESP_LOGE(TAG, "NANO: Failed to open temporary config file (%s)", temporaryFileName);
        return false;
    }

    result = fwrite(pData, 1, (size_t)writeSize, file) == (size_t)writeSize;
    if (fclose(file) != 0)
    {
        result = false;
    }

    if (result && rename(temporaryFileName, fileName) == 0)
    {
        return true;
    }

    if (result)
    {
        ESP_LOGE(TAG, "NANO: Failed to replace config file (%s)", fileName);
    }
    else
    {
        ESP_LOGE(TAG, "NANO: Failed to write temporary config file (%s)", temporaryFileName);
    }

    if (unlink(temporaryFileName) != 0 && errno != ENOENT)
    {
        ESP_LOGE(TAG, "NANO: Failed to remove temporary config file (%s)", temporaryFileName);
    }

    return false;
}

//
//  ConfigStorage_DeleteFile -
//
//  Deletes configuration file
//
// Parameters:-
//   configuration      : Type of configuration block
//   configurationIndex : Index of config to delete
//
// Return : operation success
//
bool ConfigStorage_DeleteFile(DeviceConfigurationOption configuration, uint32_t configurationIndex)
{
    // buffer for file name
    // add extra position for terminator
    char fileName[CONFIG_LITTLEFS_OBJ_NAME_LEN + 1] = {0};

    ConfigStorage_GetConfigFileName(configuration, configurationIndex, fileName);

    // Open SPIFFS config storage
    return (unlink(fileName) == 0);
}

//
//  ConfigStorage_CloseFile - Close opened file / NVS system
//
// Parameters:-
//   handle : Handle returned from ConfigStorage_OpenFile
//
// return:-
//    true - File closed ok
//    false- Error/File not open/Invalid handle
//
bool ConfigStorage_CloseFile(FILE *handle)
{
    return fclose(handle) == 0;
}

//
//  Shared IO
//
int32_t Config_IO(FILE *handle, ConfigIoType ioType, uint8_t *pData, int32_t size)
{
    FILE *file = handle;
    int32_t result = -1;
    size_t ret;
    long blobSize;

    while (true)
    {
        if (ioType == ConfigIoType_GetSize || ioType == ConfigIoType_Read)
        {
            // Get size of blob before we read it
            fseek(file, 0, SEEK_END);
            blobSize = ftell(file);

            result = (int32_t)blobSize;

            // If GetSize then finish
            if (ioType == ConfigIoType_GetSize)
            {
                break;
            }

            // Do read
            // Check room in buffer
            if ((int32_t)blobSize > size)
            {
                // error
                break;
            }

            // Read blob into pData
            fseek(file, 0, SEEK_SET);
            ret = fread(pData, 1, (size_t)blobSize, file);

            if (ret != (size_t)blobSize)
            {
                result = -1;
            }

            break;
        }
        else if (ioType == ConfigIoType_Write)
        {
            result = fwrite((const void *)pData, 1, (size_t)size, file);

            break;
        }
        else if (ioType == ConfigIoType_Append)
        {
            // get to the end of the file
            fseek(file, 0, SEEK_END);

            // append more data
            result = fwrite((const void *)pData, 1, (size_t)size, file);

            break;
        }
        else
        {
            break;
        }
    }

    return result;
}

//
//  ConfigStorage_FileSize - Return size of file
//
// Parameters:-
//   handle : Handle returned from ConfigStorage_OpenFile
//
// return:-
//    File size
//    -1 = Error/Not found/Invalid handle
//
int32_t ConfigStorage_FileSize(FILE *handle)
{
    return Config_IO(handle, ConfigIoType_GetSize, 0, 0);
}

//
//  ConfigStorage_WriteFile -  Write data to NVS system
//
// Parameters:-
//   handle    : Handle returned from ConfigStorage_OpenFile
//   pData     : Pointer data to write
//   writeSize : Size of data to write
//
// return:-
//    true - OK
//    false- Error/Not found
//
bool ConfigStorage_WriteFile(FILE *handle, uint8_t *pData, int32_t writeSize)
{
    return (Config_IO(handle, ConfigIoType_Write, pData, writeSize) == writeSize);
}

//
//  ConfigStorage_AppendFile -  Append data to NVS system
//
// Parameters:-
//   handle    : Handle returned from ConfigStorage_OpenFile
//   pData     : Pointer data to write
//   writeSize : Size of data to write
//
// return:-
//    true - OK
//    false- Error/Not found
//
bool ConfigStorage_AppendFile(FILE *handle, uint8_t *pData, int32_t writeSize)
{
    return (Config_IO(handle, ConfigIoType_Append, pData, writeSize) == writeSize);
}

//
// ConfigStorage_ReadFile - Read the data from file opened in NVS
//
// Parameters:-
//   handle : Handle returned from ConfigStorage_OpenFile
//   pData  : Ponter to where data is to be stored
//
// return:-
//    Read size
//    -1 = Error/Not found/Invalid handle
//
int32_t ConfigStorage_ReadFile(FILE *handle, uint8_t *pData, int32_t maxSizeData)
{
    return Config_IO(handle, ConfigIoType_Read, pData, maxSizeData);
}

HAL_CONFIGURATION_NETWORK *ConfigStorage_FindNetworkConfigurationBlocks()
{
    DIR *dir = opendir(NANO_LITTLEFS_BASE_PATH);
    struct dirent *dirInfo = {0};

    uint32_t configCount = 0;

    // 1st pass, count the config files
    for (;;)
    {
        dirInfo = readdir(dir);

        // check for "no more files"
        if (!dirInfo)
        {
            break;
        }

        if (strstr(dirInfo->d_name, (const char *)c_MARKER_CONFIGURATION_NETWORK_V1))
        {
            configCount++;
        }
    }

    // allocate config struct
    // allocation size
    int32_t allocationSize = sizeof(HAL_CONFIGURATION_NETWORK);

    HAL_CONFIGURATION_NETWORK *networkConfigs = (HAL_CONFIGURATION_NETWORK *)platform_malloc(allocationSize);

    // check allocation
    if (networkConfigs == NULL)
    {
        return NULL;
    }

    // clear memory
    memset(networkConfigs, 0, allocationSize);

    // set collection count
    networkConfigs->Count = configCount;

    return networkConfigs;
}

HAL_CONFIGURATION_NETWORK_WIRELESS80211 *ConfigStorage_FindNetworkWireless80211ConfigurationBlocks()
{
    DIR *dir = opendir(NANO_LITTLEFS_BASE_PATH);
    struct dirent *dirInfo = {0};

    uint32_t configCount = 0;

    // 1st pass, count the config files
    for (;;)
    {
        dirInfo = readdir(dir);

        // check for "no more files"
        if (!dirInfo)
        {
            break;
        }

        if (strstr(dirInfo->d_name, (const char *)c_MARKER_CONFIGURATION_WIRELESS80211_V1))
        {
            configCount++;
        }
    }

    // allocate config struct
    // allocation size
    int32_t allocationSize = sizeof(HAL_Configuration_Wireless80211 *);

    HAL_CONFIGURATION_NETWORK_WIRELESS80211 *networkWirelessConfigs =
        (HAL_CONFIGURATION_NETWORK_WIRELESS80211 *)platform_malloc(allocationSize);

    // check allocation
    if (networkWirelessConfigs == NULL)
    {
        return NULL;
    }

    // clear memory
    memset(networkWirelessConfigs, 0, allocationSize);

    // set collection count
    networkWirelessConfigs->Count = configCount;

    return networkWirelessConfigs;
}

HAL_CONFIGURATION_NETWORK_WIRELESSAP *ConfigStorage_FindNetworkWirelessAPConfigurationBlocks()
{
    DIR *dir = opendir(NANO_LITTLEFS_BASE_PATH);
    struct dirent *dirInfo = {0};

    uint32_t configCount = 0;

    // 1st pass, count the config files
    for (;;)
    {
        dirInfo = readdir(dir);

        // check for "no more files"
        if (!dirInfo)
        {
            break;
        }

        if (strstr(dirInfo->d_name, (const char *)c_MARKER_CONFIGURATION_WIRELESS_AP_V1))
        {
            configCount++;
        }
    }

    // allocate config struct
    // allocation size
    int32_t allocationSize = sizeof(HAL_CONFIGURATION_NETWORK_WIRELESSAP);

    HAL_CONFIGURATION_NETWORK_WIRELESSAP *networkWirelessAPConfigs =
        (HAL_CONFIGURATION_NETWORK_WIRELESSAP *)platform_malloc(allocationSize);

    // check allocation
    if (networkWirelessAPConfigs == NULL)
    {
        return NULL;
    }

    // clear memory
    memset(networkWirelessAPConfigs, 0, allocationSize);

    // set collection count
    networkWirelessAPConfigs->Count = configCount;

    return networkWirelessAPConfigs;
}

HAL_CONFIGURATION_X509_CERTIFICATE *ConfigStorage_FindX509CertificateConfigurationBlocks()
{
    DIR *dir = opendir(NANO_LITTLEFS_BASE_PATH);
    struct dirent *dirInfo = {0};

    uint32_t certCount = 0;

    // 1st pass, count the config files
    for (;;)
    {
        dirInfo = readdir(dir);

        // check for "no more files"
        if (!dirInfo)
        {
            break;
        }

        if (strstr(dirInfo->d_name, (const char *)c_MARKER_CONFIGURATION_X509CAROOTBUNDLE_V1))
        {
            certCount++;

            // there is only one CA root bundle, so we're good here
            break;
        }
    }

    // allocate config struct
    int32_t allocationSize = offsetof(HAL_CONFIGURATION_X509_CERTIFICATE, Certificates) +
                             certCount * sizeof(HAL_Configuration_X509CaRootBundle *);

    // allocate config struct
    HAL_CONFIGURATION_X509_CERTIFICATE *certificateStore =
        (HAL_CONFIGURATION_X509_CERTIFICATE *)platform_malloc(allocationSize);

    // check allocation
    if (certificateStore == NULL)
    {
        return NULL;
    }

    // clear memory
    memset(certificateStore, 0, allocationSize);

    // set collection count
    certificateStore->Count = certCount;

    if (certCount > 0)
    {
        // allocate cert struct
        HAL_Configuration_X509CaRootBundle *certificate =
            (HAL_Configuration_X509CaRootBundle *)platform_malloc(sizeof(HAL_Configuration_X509CaRootBundle));

        // check allocation
        if (certificate == NULL)
        {
            return NULL;
        }

        // clear memory
        memset(certificate, 0, sizeof(HAL_Configuration_X509CaRootBundle));

        // make sure the config block marker is set
        memcpy(
            certificate,
            c_MARKER_CONFIGURATION_X509CAROOTBUNDLE_V1,
            sizeof(c_MARKER_CONFIGURATION_X509CAROOTBUNDLE_V1));

        // get size of certificate
        certificate->CertificateSize =
            ConfigurationManager_GetConfigurationBlockSize(DeviceConfigurationOption_X509CaRootBundle, 0);

        certificateStore->Certificates[0] = certificate;
    }

    return certificateStore;
}

HAL_CONFIGURATION_X509_DEVICE_CERTIFICATE *IRAM_ATTR ConfigStorage_FindX509DeviceCertificatesConfigurationBlocks()
{
    DIR *dir = opendir(NANO_LITTLEFS_BASE_PATH);
    struct dirent *dirInfo = {0};

    uint32_t certCount = 0;

    // 1st pass, count the config files
    for (;;)
    {
        dirInfo = readdir(dir);

        // check for "no more files"
        if (!dirInfo)
        {
            break;
        }

        if (strstr(dirInfo->d_name, (const char *)c_MARKER_CONFIGURATION_X509DEVICECERTIFICATE_V1))
        {
            certCount++;

            // there is only one device cert, so we're good here
            break;
        }
    }

    // allocate config struct
    int32_t allocationSize = offsetof(HAL_CONFIGURATION_X509_DEVICE_CERTIFICATE, Certificates) +
                             certCount * sizeof(HAL_Configuration_X509DeviceCertificate *);

    // allocate config struct
    HAL_CONFIGURATION_X509_DEVICE_CERTIFICATE *deviceCertificate =
        (HAL_CONFIGURATION_X509_DEVICE_CERTIFICATE *)platform_malloc(allocationSize);

    // check allocation
    if (deviceCertificate == NULL)
    {
        return NULL;
    }

    // clear memory
    memset(deviceCertificate, 0, allocationSize);

    // set collection count
    deviceCertificate->Count = certCount;

    if (certCount > 0)
    {
        // allocate cert struct
        HAL_Configuration_X509DeviceCertificate *certificate =
            (HAL_Configuration_X509DeviceCertificate *)platform_malloc(sizeof(HAL_Configuration_X509DeviceCertificate));

        // check allocation
        if (certificate == NULL)
        {
            return NULL;
        }

        // clear memory
        memset(certificate, 0, sizeof(HAL_Configuration_X509DeviceCertificate));

        // make sure the config block marker is set
        memcpy(
            certificate,
            c_MARKER_CONFIGURATION_X509DEVICECERTIFICATE_V1,
            sizeof(c_MARKER_CONFIGURATION_X509DEVICECERTIFICATE_V1));

        // get size of certificate
        certificate->CertificateSize =
            ConfigurationManager_GetConfigurationBlockSize(DeviceConfigurationOption_X509DeviceCertificates, 0);

        deviceCertificate->Certificates[0] = certificate;
    }

    return deviceCertificate;
}

bool ConfigurationManager_GetConfigurationBlockFromStorage(
    DeviceConfigurationOption configuration,
    uint32_t configurationIndex,
    uint8_t *configurationBlock,
    int32_t maxBlockSize)
{
    FILE *handle;
    int32_t readSize = 0;

#ifdef DEBUG_CONFIG
    ets_printf("GetConfigFromStorage %d, %d\n", (int)configuration, configurationIndex);
#endif

    handle = ConfigStorage_OpenFile(configuration, configurationIndex, false, false);

    if (handle != NULL)
    {
        readSize = ConfigStorage_ReadFile(handle, configurationBlock, maxBlockSize);

#ifdef DEBUG_CONFIG
        ets_printf("GetConfigFromStorage read %d, %d size %d\n", (int)configuration, configurationIndex, readSize);
#endif

        ConfigStorage_CloseFile(handle);
    }

    return (readSize > 0);
}

int32_t ConfigurationManager_GetConfigurationBlockSize(
    DeviceConfigurationOption configuration,
    uint32_t configurationIndex)
{
    FILE *handle;
    int32_t readSize = 0;

    handle = ConfigStorage_OpenFile(configuration, configurationIndex, false, false);

    if (handle != NULL)
    {
        readSize = ConfigStorage_FileSize(handle);

        ConfigStorage_CloseFile(handle);
    }

    return readSize;
}
