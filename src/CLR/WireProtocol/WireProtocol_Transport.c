//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

// Wire Protocol channel dispatcher.
// Forwards WP_ReceiveBytes() and WP_TransmitMessage() to the channel in use: serial or the network.

#include <nanoWeak.h>
#include <nanoHAL_v2.h>
#include <WireProtocol.h>
#include <WireProtocol_Message.h>
#include <WireProtocol_Transport.h>

#if CONFIG_NF_WP_CHANNEL_NETWORK && !defined(I_AM_NANOBOOTER)
#define WP_NETWORK_ENABLED 1
#else
#define WP_NETWORK_ENABLED 0
#endif

// serial is used unless this is a nanoCLR with the network channel and the serial channel disabled
#if WP_NETWORK_ENABLED && !CONFIG_NF_WP_CHANNEL_SERIAL
#define WP_SERIAL_ENABLED 0
#else
#define WP_SERIAL_ENABLED 1
#endif

static volatile WP_ActiveChannel s_activeChannel = WP_ActiveChannel_None;

#if WP_NETWORK_ENABLED

static bool s_serialWasReady = false;

// returns true if the channel changed
static bool SwitchChannel(WP_ActiveChannel channel)
{
    if (s_activeChannel == channel)
    {
        return false;
    }

    s_activeChannel = channel;

    // anything received so far belongs to the previous channel
    WP_Message_ResetReception();

    // new session, authentication starts over
    WP_Auth_SessionChanged(channel == WP_ActiveChannel_Network);

    return true;
}

#endif

WP_ActiveChannel WP_Transport_GetActiveChannel(void)
{
    return s_activeChannel;
}

void WP_ReceiveBytes(uint8_t **ptr, uint32_t *size)
{
#if WP_NETWORK_ENABLED

    // drives the network state machine (accept, takeover, discovery)
    // when the serial channel can't be read (or isn't there) this is also where the thread waits for a client
    bool serialReady = WP_SERIAL_ENABLED && WP_Serial_IsReady();

    bool resetRequested = false;

    if (serialReady != s_serialWasReady)
    {
        s_serialWasReady = serialReady;

        if (s_activeChannel != WP_ActiveChannel_Network)
        {
            WP_Message_ResetReception();
            resetRequested = true;
        }
    }

    bool newClient = WP_Network_Poll(serialReady ? 0 : 100);

    if (resetRequested)
    {
        // the reset takes effect on the next iteration of the receive state machine, anything read now would be lost
        return;
    }

    if (WP_Network_IsConnected())
    {
        // the reception is reset by the caller before its next call, so what is read when a session starts would be
        // lost: read nothing now
        if (SwitchChannel(WP_ActiveChannel_Network) || newClient)
        {
            return;
        }

        WP_Network_Receive(ptr, size);

        return;
    }

    // client is gone (or never was), back to serial
    if (SwitchChannel(WP_SERIAL_ENABLED ? WP_ActiveChannel_Serial : WP_ActiveChannel_None))
    {
        return;
    }

#else

    s_activeChannel = WP_ActiveChannel_Serial;

#endif

#if WP_SERIAL_ENABLED

#if WP_NETWORK_ENABLED
    if (!serialReady)
    {
        // nothing to read from
        return;
    }
#endif

    WP_Serial_ReceiveBytes(ptr, size);

#else

    // nothing to read from: the network channel is the only one and there is no client
    // (the poll above waited for a connection)
    (void)ptr;
    (void)size;

#endif
}

uint8_t WP_TransmitMessage(WP_Message *message)
{
#if WP_NETWORK_ENABLED

    uint8_t result = false;

    if (!WP_Transport_Lock())
    {
        // can't guarantee that header and payload go out together
        return false;
    }

    if (s_activeChannel == WP_ActiveChannel_Network)
    {
        result = WP_Network_Transmit(
            (const uint8_t *)&message->m_header,
            sizeof(message->m_header),
            message->m_payload,
            message->m_header.m_size);
    }
#if WP_SERIAL_ENABLED
    else
    {
        result = WP_Serial_TransmitMessage(message);
    }
#endif

    WP_Transport_Unlock();

    return result;

#else

    return WP_Serial_TransmitMessage(message);

#endif
}

void WP_CheckAvailableIncomingData()
{
#if WP_SERIAL_ENABLED
    WP_Serial_CheckAvailableIncomingData();
#endif
}

void WP_Transport_DropClient(void)
{
#if WP_NETWORK_ENABLED
    // wait a while before accepting another client
    WP_Network_DropClient(1000);
#endif
}

// provided as weak to be replaced by actual implementation by the platform HAL, when required
__nfweak void WP_Serial_CheckAvailableIncomingData(void)
{
}

__nfweak bool WP_Serial_IsReady(void)
{
    return true;
}

__nfweak void WP_Serial_Flush(void)
{
}

void WP_Transport_Flush(void)
{
#if WP_SERIAL_ENABLED
    // the network channel sends synchronously
    if (s_activeChannel != WP_ActiveChannel_Network)
    {
        WP_Serial_Flush();
    }
#endif
}
