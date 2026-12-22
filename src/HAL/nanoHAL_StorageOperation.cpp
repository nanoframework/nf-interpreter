//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <nanoHAL.h>
#include <nanoHAL_v2.h>
#include <nanoWeak.h>
#include <nanoCLR_Runtime.h>
#include <nanoCLR_Types.h>
#include <nanoPAL_FileSystem.h>
#include <nanoCLR_FileStream.h>
#include <nanoHAL_StorageOperation.h>
#include <nf_sys_io_filesystem.h>
#include <WireProtocol_MonitorCommands.h>

#if CONFIG_NF_FEATURE_HAS_ACCESSIBLE_STORAGE

uint32_t HAL_StorageOperation(uint8_t operation, uint32_t dataLength, uint32_t offset, uint8_t *data)
{
    char *storageName = NULL;
    char *rootName = NULL;
    char *relativePath = NULL;
    uint8_t *fileData = NULL;
    uint32_t rootNameLength = 0;
    FileSystemVolume *volume = NULL;
    StorageOperationErrorCode errorCode = StorageOperationErrorCode::NoError;

    // point to the storage name in the data buffer
    storageName = (char *)data;

    // split the path into root name and relative path
    if (FAILED(CLR_RT_FileStream::SplitFilePath(storageName, rootName, rootNameLength, relativePath)))
    {
        errorCode = StorageOperationErrorCode::PlatformError;
        goto done;
    }

    // find the volume for this path
    volume = FileSystemVolumeList::FindVolume(rootName, rootNameLength);

    if (volume == NULL)
    {
        errorCode = StorageOperationErrorCode::PlatformError;
        goto done;
    }

    // point to the file data in the data buffer (after the storage name and null terminator)
    fileData = (uint8_t *)(data + hal_strlen_s(storageName) + 1);

    if (operation == StorageOperation_Monitor::StorageOperation_Write)
    {
        void *fileHandle = NULL;
        char *lastSeparator;
        int bytesWritten = 0;
        HRESULT deleteResult;

        // extract parent directory from relative path and create it if needed
        lastSeparator = strrchr(relativePath, '\\');
        if (lastSeparator == NULL)
        {
            lastSeparator = strrchr(relativePath, '/');
        }

        if (lastSeparator != NULL && lastSeparator != relativePath)
        {
            // terminate the path in place at the parent directory...
            char separator = *lastSeparator;
            HRESULT createResult;

            *lastSeparator = '\0';
            createResult = volume->CreateDirectory(relativePath);

            // ... restore the separator as the full path is still required bellow
            *lastSeparator = separator;

            if (FAILED(createResult))
            {
                errorCode = StorageOperationErrorCode::WriteError;
                goto done;
            }
        }

        // Open() below doesn't truncate, so remove an existing file to start the write from an empty one
        deleteResult = volume->Delete(relativePath, false);

        // a missing file, or a volume without Delete, is the normal case; any other failure would leave
        // the previous content in place and the write would produce a file with a stale tail
        if (FAILED(deleteResult) && deleteResult != CLR_E_FILE_NOT_FOUND && deleteResult != CLR_E_NOT_SUPPORTED)
        {
            errorCode = StorageOperationErrorCode::WriteError;
            goto done;
        }

        // open the file (creates it, if it doesn't exist)
        if (FAILED(volume->Open(relativePath, FileAccess_Write, fileHandle)))
        {
            errorCode = StorageOperationErrorCode::WriteError;
            goto done;
        }

        // write the data
        if (FAILED(volume->Write(fileHandle, fileData, (int)dataLength, &bytesWritten)))
        {
            errorCode = StorageOperationErrorCode::WriteError;
            volume->Close(fileHandle);
            goto done;
        }

        // close file
        volume->Close(fileHandle);

        if ((uint32_t)bytesWritten != dataLength)
        {
            // failed to write expected number of bytes
            errorCode = StorageOperationErrorCode::WriteError;
        }
    }
    else if (operation == StorageOperation_Monitor::StorageOperation_Append)
    {
        void *fileHandle = NULL;
        int64_t position;
        int bytesWritten = 0;

        // open the file
        if (FAILED(volume->Open(relativePath, FileAccess_Write, fileHandle)))
        {
            errorCode = StorageOperationErrorCode::WriteError;
            goto done;
        }

        // seek to the end, to append
        if (FAILED(volume->Seek(fileHandle, 0, SEEKORIGIN_END, &position)))
        {
            errorCode = StorageOperationErrorCode::WriteError;
            volume->Close(fileHandle);
            goto done;
        }

        // validate that the seek position matches the offset provided
        if (position != offset)
        {
            errorCode = StorageOperationErrorCode::WriteError;
            volume->Close(fileHandle);
            goto done;
        }

        // append the data
        if (FAILED(volume->Write(fileHandle, fileData, (int)dataLength, &bytesWritten)))
        {
            errorCode = StorageOperationErrorCode::WriteError;
            volume->Close(fileHandle);
            goto done;
        }

        // close file
        volume->Close(fileHandle);

        if ((uint32_t)bytesWritten != dataLength)
        {
            // failed to write expected number of bytes
            errorCode = StorageOperationErrorCode::WriteError;
        }
    }
    else if (operation == StorageOperation_Monitor::StorageOperation_Delete)
    {
        // remove the file
        if (FAILED(volume->Delete(relativePath, false)))
        {
            errorCode = StorageOperationErrorCode::DeleteError;
        }
    }

done:

    return errorCode;
}

#endif // CONFIG_NF_FEATURE_HAS_ACCESSIBLE_STORAGE
