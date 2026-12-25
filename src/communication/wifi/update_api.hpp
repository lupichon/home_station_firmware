/**
 * @file    update_api.hpp
 * @brief   HTTP routes to update the firmware over the air.
 * @author  Lucas Pichon
 * @date    2026-11-16
 */

#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include <Update.h>
#include <functional>

#include "./pages/wifi_update_page.hpp"


// ============================================================
// UpdateApi class definition
// ============================================================

class UpdateApi
{
    // ── Private members ───────────────────────────────────────────────────
    private:
        std::function<void(bool, const String&)> onStart;    // Called when the update starts, with success status and file name
        std::function<void(bool, size_t)> onProgress;        // Called during the update with success status and bytes written
        std::function<void(bool)> onEnd;                     // Called when the update ends, with success status
        std::function<void(bool)> onFinished;                // Called once the upload has been answered
        std::function<void()> onUploadAborted;               // Called if the upload is aborted

        bool updateReady = false;
        bool updateFailed = false;
        bool updateSucceeded = false;
        bool abortNotified = false;
        bool chunkValid = false;
        bool chunkFailed = false;
        size_t expectedSize = 0;
        size_t bytesWritten = 0;
        size_t chunkBytesReceived = 0;

        void handleStart(WebServer& server);
        void handleChunkResult(WebServer& server);
        void handleChunkRaw(WebServer& server);
        void handleEnd(WebServer& server);
        void handleAbort(WebServer& server);
        void failUpdate(bool notifyAborted);

    // ── Public interface ────────────────────────────────────────────────────
    public:
        /**
         * @brief Register the update page and the firmware upload on /update.
         */
        void install(WebServer& server);

        /**
         * @brief Check if an update is currently in progress.
         * @return True if an update is in progress, false otherwise.
         */
        bool isUpdating() const;

        // Set the callbacks for the update process
        void setOnStart(std::function<void(bool, const String&)> cb);
        void setOnProgress(std::function<void(bool, size_t)> cb);
        void setOnEnd(std::function<void(bool)> cb);
        void setOnFinished(std::function<void(bool)> cb);
        void setOnUploadAborted(std::function<void()> cb);
};


// ============================================================
// Implementations of UpdateApi methods
// ============================================================

inline void UpdateApi::setOnStart(std::function<void(bool, const String&)> cb)
{
    onStart = cb;
}

inline void UpdateApi::setOnProgress(std::function<void(bool, size_t)> cb)
{
    onProgress = cb;
}

inline void UpdateApi::setOnEnd(std::function<void(bool)> cb)
{
    onEnd = cb;
}
inline void UpdateApi::setOnFinished(std::function<void(bool)> cb)
{
    onFinished = cb;
}

inline void UpdateApi::setOnUploadAborted(std::function<void()> cb)
{
    onUploadAborted = cb;
}

inline bool UpdateApi::isUpdating() const
{
    return updateReady && !updateFailed;
}

inline void UpdateApi::install(WebServer& server)
{
    server.on("/update", HTTP_GET,  [&server]() { server.send(200, "text/html", WIFI_UPDATE_PAGE); });
    server.on("/update/start", HTTP_POST, [this, &server]() { handleStart(server); });
    server.on("/update/chunk", HTTP_POST,
              [this, &server]() { handleChunkResult(server); },
              [this, &server]() { handleChunkRaw(server); });
    server.on("/update/end", HTTP_POST, [this, &server]() { handleEnd(server); });
    server.on("/update/abort", HTTP_POST, [this, &server]() { handleAbort(server); });
}

inline void UpdateApi::handleStart(WebServer& server)
{
    if (isUpdating() || updateSucceeded)
    {
        server.send(409, "text/plain", "An update is already in progress");
        return;
    }

    long requestedSize = server.arg("size").toInt();
    String filename = server.arg("filename");
    expectedSize = requestedSize > 0 ? static_cast<size_t>(requestedSize) : 0;
    bytesWritten = 0;
    updateSucceeded = false;
    updateFailed = false;
    abortNotified = false;
    chunkValid = false;
    chunkFailed = false;

    updateReady = expectedSize > 0 && Update.begin(expectedSize);
    updateFailed = !updateReady;
    if (onStart) onStart(updateReady, filename);

    if (updateReady)
    {
        server.send(200, "text/plain", "Ready");
    }
    else
    {
        server.send(500, "text/plain", "Could not begin firmware update");
    }
}

inline void UpdateApi::handleChunkRaw(WebServer& server)
{
    HTTPRaw& raw = server.raw();

    if (raw.status == RAW_START)
    {
        long requestedOffset = server.arg("offset").toInt();
        chunkBytesReceived = 0;
        chunkFailed = false;
        chunkValid = isUpdating()
            && server.hasArg("offset")
            && requestedOffset >= 0
            && static_cast<size_t>(requestedOffset) == bytesWritten;

        if (!chunkValid)
        {
            chunkFailed = true;
            failUpdate(true);
        }
    }
    else if (raw.status == RAW_WRITE)
    {
        chunkBytesReceived += raw.currentSize;
        if (!chunkValid || chunkFailed)
        {
            return;
        }

        if (bytesWritten > expectedSize || raw.currentSize > expectedSize - bytesWritten)
        {
            chunkFailed = true;
            failUpdate(false);
            if (onProgress) onProgress(false, 0);
            return;
        }

        size_t written = Update.write(raw.buf, raw.currentSize);
        bool success = written == raw.currentSize;
        bytesWritten += written;
        if (!success)
        {
            chunkFailed = true;
            failUpdate(false);
        }
        if (onProgress) onProgress(success, written);
    }
    else if (raw.status == RAW_END)
    {
        if (chunkBytesReceived == 0)
        {
            chunkFailed = true;
            failUpdate(false);
        }
        chunkValid = chunkValid && !chunkFailed;
    }
    else if (raw.status == RAW_ABORTED)
    {
        chunkFailed = true;
        chunkValid = false;
        failUpdate(true);
    }
}

inline void UpdateApi::handleChunkResult(WebServer& server)
{
    if (!chunkValid || chunkFailed)
    {
        server.send(400, "text/plain", "Firmware chunk rejected");
        return;
    }

    server.send(200, "text/plain", String(bytesWritten));
}

inline void UpdateApi::handleEnd(WebServer& server)
{
    bool success = isUpdating()
        && !updateFailed
        && bytesWritten == expectedSize
        && !Update.hasError()
        && Update.end(false);

    updateSucceeded = success;
    updateFailed = !success;
    updateReady = false;
    if (!success && Update.isRunning()) Update.abort();

    if (onEnd) onEnd(success);
    server.send(success ? 200 : 500, "text/plain", success ? "OK" : "Firmware update failed");
    if (onFinished) onFinished(success);
}

inline void UpdateApi::handleAbort(WebServer& server)
{
    if (updateSucceeded)
    {
        server.send(409, "text/plain", "Firmware update already finalized");
        return;
    }

    failUpdate(true);
    server.send(200, "text/plain", "Update aborted");
}

inline void UpdateApi::failUpdate(bool notifyAborted)
{
    if (updateReady && Update.isRunning()) Update.abort();
    updateReady = false;
    updateFailed = true;
    updateSucceeded = false;

    if (notifyAborted && !abortNotified)
    {
        abortNotified = true;
        if (onUploadAborted) onUploadAborted();
    }
}
