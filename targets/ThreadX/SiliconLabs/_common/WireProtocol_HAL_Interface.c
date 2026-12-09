//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <target_platform.h>

#include <nanoHAL_v2.h>
#include <WireProtocol.h>
#include <WireProtocol_Message.h>

#include <platform.h>
#include <tx_api.h>

#if CONFIG_NF_WP_TRANSPORT_SERIAL
#include <sl_iostream_init_instances.h>
#include <sl_iostream_handles.h>
#elif CONFIG_NF_WP_TRANSPORT_USB_CDC

#include <sl_usbd_core.h>
#include <sl_usbd_class_cdc.h>
#include <sl_usbd_class_cdc_acm.h>
#include <sl_usbd_class_cdc_acm_instances.h>
#endif

#if defined(TRACE_MASK) && (TRACE_MASK & TRACE_VERBOSE) != 0
// used WP_Message_Process() and methods it calls to avoid flooding TRACE
extern uint32_t traceLoopCounter;
#endif

void WP_ReceiveBytes(uint8_t **ptr, uint32_t *size)
{
    // save for later comparison
    uint32_t requestedSize = *size;
    sl_status_t requestResult;

#if CONFIG_NF_WP_TRANSPORT_SERIAL
    size_t bytesRead;
#elif CONFIG_NF_WP_TRANSPORT_USB_CDC
    bool conn = false;
    uint32_t bytesRead;
#endif

    // check for requests with 0 size
    if (*size)
    {
#if CONFIG_NF_WP_TRANSPORT_USB_CDC
        // check if device is connected
        sl_usbd_cdc_acm_is_enabled(sl_usbd_cdc_acm_acm0_number, &conn);

        if (!conn)
        {
            // device is not connected
            tx_thread_sleep(10);
            return;
        }
#endif

#if CONFIG_NF_WP_TRANSPORT_SERIAL
        // blocking receive as SL API does not support non-blocking
        requestResult = sl_iostream_read(sl_iostream_vcom_handle, *ptr, requestedSize, &bytesRead);
#elif CONFIG_NF_WP_TRANSPORT_USB_CDC
        requestResult = sl_usbd_cdc_acm_read(sl_usbd_cdc_acm_acm0_number, *ptr, requestedSize, 200, &bytesRead);
#endif

        // Warning: Including TRACE_VERBOSE will NOT output the following TRACE on every loop of the statemachine to
        // avoid flooding the trace.
        TRACE_LIMIT(TRACE_VERBOSE, 100, "RXMSG: Expecting %d bytes, received %d.\n", requestedSize, read);

#if CONFIG_NF_WP_TRANSPORT_SERIAL
        if (requestResult == SL_STATUS_EMPTY)
        {
            // hang here for a bit
            tx_thread_sleep(10);
        }
        else
#endif
            if (requestResult == SL_STATUS_OK)
        {
            // update pointer and size
            *ptr += bytesRead;
            *size -= bytesRead;
        }
#if CONFIG_NF_WP_TRANSPORT_USB_CDC
        else if (requestResult != SL_STATUS_TIMEOUT)
        {
            // the read can fail at once, don't spin on it
            tx_thread_sleep(10);
        }
#endif
    }

    return;
}

uint8_t WP_TransmitMessage(WP_Message *message)
{
#if CONFIG_NF_WP_TRANSPORT_USB_CDC
    bool conn = false;
    uint32_t dummy = 0;
#endif

    TRACE_WP_HEADER(WP_TXMSG, message);

#if CONFIG_NF_WP_TRANSPORT_USB_CDC
    // check if device is connected
    sl_usbd_cdc_acm_is_enabled(sl_usbd_cdc_acm_acm0_number, &conn);

    if (!conn)
    {
        // device is not connected
        return false;
    }
#endif

#if CONFIG_NF_WP_TRANSPORT_SERIAL
    // non-blocking transmit
    if (sl_iostream_write(sl_iostream_vcom_handle, (uint8_t *)&message->m_header, sizeof(message->m_header)) !=
        SL_STATUS_OK)
#elif CONFIG_NF_WP_TRANSPORT_USB_CDC
    if (sl_usbd_cdc_acm_write(
            sl_usbd_cdc_acm_acm0_number,
            (uint8_t *)&message->m_header,
            sizeof(message->m_header),
            20,
            &dummy) != SL_STATUS_OK)
#endif

    {
        return false;
    }

    // if there is anything on the payload send it to the output stream
    if (message->m_header.m_size && message->m_payload)
    {
#if CONFIG_NF_WP_TRANSPORT_SERIAL
        // non-blocking transmit
        if (sl_iostream_write(sl_iostream_vcom_handle, message->m_payload, message->m_header.m_size) != SL_STATUS_OK)
#elif CONFIG_NF_WP_TRANSPORT_USB_CDC
        if (sl_usbd_cdc_acm_write(
                sl_usbd_cdc_acm_acm0_number,
                message->m_payload,
                message->m_header.m_size,
                200,
                &dummy) != SL_STATUS_OK)
#endif
        {
            return false;
        }
    }

    return true;
}

void WP_Transport_Flush(void)
{
    tx_thread_sleep((TX_TIMER_TICKS_PER_SECOND / 100) > 0 ? (TX_TIMER_TICKS_PER_SECOND / 100) : 1);
}
