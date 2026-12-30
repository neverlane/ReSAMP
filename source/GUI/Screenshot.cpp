#include "Screenshot.h"

#include "../App/App.h"
#include "../App/Skeleton.h"
#include "../Core/FileMgr.h"
#include "../Core/Log.h"
#include "../Core/Platform/platform.h"
#include "../Core/Threading/Thread.h"
#include "../Renderer/RwStuff/Setup.h"
#include "ClientConfig.h"
#include "Windows/ChatWindow.h"

#include <SDL3/SDL.h>
#include <deque>
#include <mutex>
#include <stb/stb_image_write.h>
#include <thread>

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#define MAX_SCREENSHOTS 1000
// libjpeg's default quality, which the original kept
#define PHOTO_QUALITY 75

struct Screenshot
{
    std::string path;
    int index;
    bool photo;
    int32 width;
    int32 height;
    std::vector<uint8> pixels;
};

struct SavedScreenshot
{
    int index;
    bool saved;
};

// the writer joins on exit, a screenshot being written isn't cut off
struct ScreenshotWriter
{
    std::thread thread;
    ~ScreenshotWriter()
    {
        if (thread.joinable())
            thread.join();
    }
};

static bool s_bRequested;
// names below it are taken or being written
static int s_nFirstFree;
static int s_nFirstFreePhoto = 1;
static std::mutex s_mutex;
static std::deque<Screenshot> s_pending;
static std::vector<SavedScreenshot> s_saved;
static bool s_bWriting;
static ScreenshotWriter s_writer;

void ClientRequestScreenshot()
{
    s_bRequested = true;
}

// sa-mp's ClientFindScreenshotFilename: the first free screens\sa-mp-NNN.png, the last name when all are taken
static int FindScreenshotFilename(char* path, size_t size)
{
    int index;
    for (index = s_nFirstFree;; index++)
    {
        snprintf(path, size, "%s\\screens\\sa-mp-%03i.png", ClientGetDataDirectory(), index);
        if (index == MAX_SCREENSHOTS - 1 || !PathExists(path))
            break;
    }
    // a screenshot still being written has no file yet
    s_nFirstFree = index < MAX_SCREENSHOTS - 1 ? index + 1 : index;
    return index;
}

static void WriteToFile(void* context, void* data, int size)
{
    fwrite(data, 1, size, (FILE*)context);
}

// the encoding takes far longer than the frame, it's done off the main thread
static void WriteScreenshots()
{
    for (;;)
    {
        Screenshot shot;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            if (s_pending.empty())
            {
                s_bWriting = false;
                return;
            }
            shot = std::move(s_pending.front());
            s_pending.pop_front();
        }
        const size_t numPixels = (size_t)shot.width * shot.height;
        for (size_t i = 0; i < numPixels; i++)
        {
            shot.pixels[i * 3 + 0] = shot.pixels[i * 4 + 0];
            shot.pixels[i * 3 + 1] = shot.pixels[i * 4 + 1];
            shot.pixels[i * 3 + 2] = shot.pixels[i * 4 + 2];
        }
        bool bSaved = false;
        FILE* file = fopen(shot.path.c_str(), "wb");
        if (file)
        {
            if (shot.photo)
                bSaved = stbi_write_jpg_to_func(WriteToFile, file, shot.width, shot.height, 3, shot.pixels.data(), PHOTO_QUALITY) != 0;
            else
                bSaved = stbi_write_png_to_func(WriteToFile, file, shot.width, shot.height, 3, shot.pixels.data(), shot.width * 3) != 0;
            bSaved = fclose(file) == 0 && bSaved;
        }
        if (shot.photo)
        {
            if (!bSaved)
                CLog::Print("! photo gallery%d.jpg wasn't saved", shot.index);
            continue;
        }
        std::lock_guard<std::mutex> lock(s_mutex);
        s_saved.push_back({shot.index, bSaved});
    }
}

// deviation: sa-mp saves the front buffer's client area through D3DXSaveSurfaceToFile, here stb writes the frame
// being presented (RsGrabScreen reads it back)
static bool GrabClientArea(Screenshot& shot)
{
    rw::Image* pImage = RsGrabScreen(Scene.camera);
    if (!pImage)
        return false;
    shot.width = pImage->width;
    shot.height = pImage->height;
    // rgba rows, the writer packs them to rgb
    shot.pixels.resize((size_t)shot.width * shot.height * 4);
    for (int32 y = 0; y < shot.height; y++)
        memcpy(shot.pixels.data() + (size_t)y * shot.width * 4, pImage->pixels + y * pImage->stride, shot.width * 4);
    pImage->destroy();
    return true;
}

static bool SaveScreen(const char* path, int index, bool photo)
{
    char resolved[MAX_RESOLVED_PATH];
    Screenshot shot;
    shot.index = index;
    shot.photo = photo;
    // the path's resolve isn't thread safe (the case cache), it's done here
    shot.path = ResolveGamePath(path, resolved, sizeof(resolved));
    if (!GrabClientArea(shot))
        return false;
    bool bStart;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_pending.push_back(std::move(shot));
        bStart = !s_bWriting;
        s_bWriting = true;
    }
    if (!bStart)
        return true;
    if (s_writer.thread.joinable())
        s_writer.thread.join();
    s_writer.thread = CThread::Start("Screenshots", THREADPRIORITY_LOW, WriteScreenshots);
    return true;
}

static void TakeScreenshot()
{
    char path[GAME_MAX_PATH];
    const int index = FindScreenshotFilename(path, sizeof(path));
    if (!SaveScreen(path, index, false))
        pChatWindow->AddDebugMessage("Unable to save screenshot.");
}

void SavePhotoToGallery()
{
    std::string path;
    int index;
    // a photo still being written has no file yet
    do
    {
        index = s_nFirstFreePhoto++;
        path = CFileMgr::GetUserPath(("Gallery" PATH_SEPARATOR_STRING "gallery" + std::to_string(index) + ".jpg").c_str());
    }
    while (PathExists(path.c_str()));
    if (!SaveScreen(path.c_str(), index, true))
        CLog::Print("! photo gallery%d.jpg wasn't saved", index);
}

bool IsScreenshotRequested()
{
    return s_bRequested;
}

void ClientProcessScreenshot()
{
    if (s_bRequested)
    {
        s_bRequested = false;
        if (pChatWindow)
            TakeScreenshot();
    }

    std::vector<SavedScreenshot> saved;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_saved.empty())
            return;
        saved.swap(s_saved);
    }
    if (!pChatWindow)
        return;
    for (const SavedScreenshot& shot : saved)
    {
        if (shot.saved)
            pChatWindow->AddInfoMessage("Screenshot Taken - sa-mp-%03i.png", shot.index);
        else
            pChatWindow->AddDebugMessage("Unable to save screenshot.");
    }
}
