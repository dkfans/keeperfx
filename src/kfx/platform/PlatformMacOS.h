#ifndef PLATFORM_MACOS_H
#define PLATFORM_MACOS_H

#include "kfx/platform/IPlatform.h"

/** macOS desktop platform (POSIX + SDL3; modelled on PlatformLinux). */
class PlatformMacOS : public IPlatform {
public:
    const char* GetOSVersion() const override;
    const void* GetImageBase() const override;
    const char* GetWineVersion() const override;
    const char* GetWineHost() const override;

    TbFileFind* FileFindFirst(const char* filespec, TbFileEntry* entry) override;

    const char* GetUserPrefDir() override;

    void   SetRedbookVolume(SoundVolume vol) override;
    TbBool PlayRedbookTrack(int track) override;
    void   PauseRedbookTrack() override;
    void   ResumeRedbookTrack() override;
    void   StopRedbookTrack() override;

    int  InitSteam() override;
    void ShutdownSteam() override;

    bool VideoInit() override;
};

#endif // PLATFORM_MACOS_H
