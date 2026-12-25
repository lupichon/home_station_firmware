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

        void handleResult(WebServer& server);
        void handleUpload(WebServer& server);

    // ── Public interface ────────────────────────────────────────────────────
    public:
        /**
         * @brief Register the update page and the firmware upload on /update.
         */
        void install(WebServer& server);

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

inline void UpdateApi::install(WebServer& server)
{
    server.on("/update", HTTP_GET,  [&server]() { server.send(200, "text/html", WIFI_UPDATE_PAGE); });
    server.on("/update", HTTP_POST, [this, &server]() { handleResult(server); },
                                    [this, &server]() { handleUpload(server); });
}

inline void UpdateApi::handleResult(WebServer& server)
{
    bool success = updateSucceeded && !updateFailed && !Update.hasError();
    server.send(success ? 200 : 500, "text/plain", success ? "OK" : "Update failed");

    if (onFinished) onFinished(success);
}

inline void UpdateApi::handleUpload(WebServer& server)
{
    HTTPUpload& upload = server.upload();

    if (upload.status == UPLOAD_FILE_START)
    {
        updateSucceeded = false;
        updateReady = Update.begin(UPDATE_SIZE_UNKNOWN);
        updateFailed = !updateReady;
        if (onStart) onStart(updateReady, upload.filename);
    }
    else if (upload.status == UPLOAD_FILE_WRITE)
    {
        bool success;
        size_t bytesWritten = 0;
        if (!updateReady || updateFailed)
        {
            success = false;
            bytesWritten = 0;
        }
        else
        {
            bytesWritten = Update.write(upload.buf, upload.currentSize);
            success = bytesWritten == upload.currentSize;
            if (!success)
            {
                updateFailed = true;
                updateReady = false;
                if (Update.isRunning()) Update.abort();
            }
        }
        
        if (onProgress) onProgress(success, bytesWritten);
    }
    else if (upload.status == UPLOAD_FILE_END)
    {
        bool success = updateReady && !updateFailed && Update.end(true);
        updateSucceeded = success;
        updateFailed = !success;
        updateReady = false;
        if (!success && Update.isRunning()) Update.abort();
        if (onEnd) onEnd(success);
    }
    else if (upload.status == UPLOAD_FILE_ABORTED)
    {
        if (updateReady && Update.isRunning()) Update.abort();
        updateReady = false;
        if (!updateSucceeded) updateFailed = true;
        if (onUploadAborted) onUploadAborted();
    }
}
