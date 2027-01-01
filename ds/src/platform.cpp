// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
//
// What the engine asks of the machine it runs on (melonDS's Platform.h).

#include "Platform.h"

#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#ifdef __ANDROID__
#include <android/log.h>
#endif

#include "console.h"

namespace melonDS::Platform {

void SignalStop(StopReason, void* userdata) {
    static_cast<Console*>(userdata)->Off();
}

// Files: only a homebrew game's card and the like ask for one; they get none of ours

static FILE* Of(FileHandle* f) {
    return reinterpret_cast<FILE*>(f);
}
std::string GetLocalFilePath(const std::string& name) {
    return name;
}
bool FileExists(const std::string& name) {
    return access(name.c_str(), F_OK) == 0;
}
bool LocalFileExists(const std::string& name) {
    return FileExists(name);
}
FileHandle* OpenFile(const std::string& path, FileMode mode) {
    const bool there = FileExists(path);
    if ((mode & NoCreate) && !there) {
        return nullptr;
    }
    std::string how = (mode & Append)                                      ? "a"
                      : !(mode & Write)                                    ? "r"
                      : ((mode & Preserve) && (mode & Read) && there)      ? "r+"
                      : (mode & Read)                                      ? "w+"
                                                                           : "w";
    how += (mode & Text) ? "" : "b";
    return reinterpret_cast<FileHandle*>(std::fopen(path.c_str(), how.c_str()));
}
FileHandle* OpenLocalFile(const std::string& path, FileMode mode) {
    return OpenFile(path, mode);
}
bool CheckFileWritable(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "ab");
    return f && std::fclose(f) == 0;
}
bool CheckLocalFileWritable(const std::string& path) {
    return CheckFileWritable(path);
}
bool CloseFile(FileHandle* f) {
    return std::fclose(Of(f)) == 0;
}
bool IsEndOfFile(FileHandle* f) {
    return std::feof(Of(f)) != 0;
}
bool FileReadLine(char* s, int n, FileHandle* f) {
    return std::fgets(s, n, Of(f)) != nullptr;
}
u64 FilePosition(FileHandle* f) {
    return ftello(Of(f));
}
bool FileSeek(FileHandle* f, s64 offset, FileSeekOrigin origin) {
    return fseeko(Of(f), offset, origin == FileSeekOrigin::Start ? SEEK_SET : origin == FileSeekOrigin::Current ? SEEK_CUR : SEEK_END) == 0;
}
void FileRewind(FileHandle* f) {
    std::rewind(Of(f));
}
u64 FileRead(void* data, u64 size, u64 count, FileHandle* f) {
    return std::fread(data, size, count, Of(f));
}
bool FileFlush(FileHandle* f) {
    return std::fflush(Of(f)) == 0;
}
u64 FileWrite(const void* data, u64 size, u64 count, FileHandle* f) {
    return std::fwrite(data, size, count, Of(f));
}
u64 FileWriteFormatted(FileHandle* f, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    const int n = std::vfprintf(Of(f), fmt, args);
    va_end(args);
    return n < 0 ? 0 : n;
}
u64 FileLength(FileHandle* f) {
    struct stat st{};
    std::fflush(Of(f));
    return fstat(fileno(Of(f)), &st) == 0 ? st.st_size : 0;
}

void Log(LogLevel level, const char* fmt, ...) {
    if (level == Debug) {
        return;
    }
    va_list args;
    va_start(args, fmt);
#ifdef __ANDROID__
    __android_log_vprint(level == Info ? ANDROID_LOG_INFO : level == Warn ? ANDROID_LOG_WARN : ANDROID_LOG_ERROR, "AlizeDS", fmt, args);
#else
    std::vfprintf(stderr, fmt, args);
#endif
    va_end(args);
}

// Threads

struct Thread {
    std::thread t;
};
Thread* Thread_Create(std::function<void()> func) {
    return new Thread{std::thread([func = std::move(func)] {
#ifdef __ANDROID__
        nice(-8);
#endif
        func();
    })};
}
void Thread_Wait(Thread* thread) {
    if (thread->t.joinable()) {
        thread->t.join();
    }
}
void Thread_Free(Thread* thread) {
    if (thread->t.joinable()) {
        thread->t.detach();
    }
    delete thread;
}

struct Semaphore {
    std::mutex m;
    std::condition_variable c;
    int n = 0;
};
Semaphore* Semaphore_Create() {
    return new Semaphore;
}
void Semaphore_Free(Semaphore* s) {
    delete s;
}
void Semaphore_Reset(Semaphore* s) {
    std::lock_guard l(s->m);
    s->n = 0;
}
void Semaphore_Wait(Semaphore* s) {
    std::unique_lock l(s->m);
    s->c.wait(l, [s] { return s->n > 0; });
    s->n--;
}
bool Semaphore_TryWait(Semaphore* s, int ms) {
    std::unique_lock l(s->m);
    if (!s->c.wait_for(l, std::chrono::milliseconds(ms), [s] { return s->n > 0; })) {
        return false;
    }
    s->n--;
    return true;
}
void Semaphore_Post(Semaphore* s, int count) {
    {
        std::lock_guard l(s->m);
        s->n += count;
    }
    s->c.notify_all();
}

struct Mutex {
    std::mutex m;
};
Mutex* Mutex_Create() {
    return new Mutex;
}
void Mutex_Free(Mutex* m) {
    delete m;
}
void Mutex_Lock(Mutex* m) {
    m->m.lock();
}
void Mutex_Unlock(Mutex* m) {
    m->m.unlock();
}
bool Mutex_TryLock(Mutex* m) {
    return m->m.try_lock();
}

void Sleep(u64 us) {
    std::this_thread::sleep_for(std::chrono::microseconds(us));
}
u64 GetUSCount() {
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
u64 GetMSCount() {
    return GetUSCount() / 1000;
}

// Saves

void WriteNDSSave(const u8* data, u32 size, u32, u32, void* userdata) {
    static_cast<Console*>(userdata)->Saved(data, size);
}
void WriteGBASave(const u8*, u32, u32, u32, void*) {}
void WriteFirmware(const Firmware&, u32, u32, void*) {}
void WriteDateTime(int, int, int, int, int, int, void*) {}

// Nobody around, no network

void MP_Begin(void*) {}
void MP_End(void*) {}
int MP_SendPacket(u8*, int, u64, void*) { return 0; }
int MP_RecvPacket(u8*, u64*, void*) { return 0; }
int MP_SendCmd(u8*, int, u64, void*) { return 0; }
int MP_SendReply(u8*, int, u64, u16, void*) { return 0; }
int MP_SendAck(u8*, int, u64, void*) { return 0; }
int MP_RecvHostPacket(u8*, u64*, void*) { return 0; }
u16 MP_RecvReplies(u8*, u64, u16, void*) { return 0; }
int Net_SendPacket(u8*, int, void*) { return 0; }
int Net_RecvPacket(u8*, void*) { return 0; }

// Only a DSi has cameras and that sound format

void Camera_Start(int, void*) {}
void Camera_Stop(int, void*) {}
void Camera_CaptureFrame(int, u32* frame, int width, int height, bool yuv, void*) {
    std::memset(frame, 0, static_cast<size_t>(width) * height * (yuv ? 2 : 4));
}
AACDecoder* AAC_Init() { return nullptr; }
void AAC_DeInit(AACDecoder*) {}
bool AAC_Configure(AACDecoder*, int, int) { return false; }
bool AAC_DecodeFrame(AACDecoder*, const void*, int, void*, int) { return false; }

void Mic_Start(void*) {}
void Mic_Stop(void*) {}
int Mic_ReadInput(s16* data, int n, void* userdata) {
    return static_cast<Console*>(userdata)->Breath(data, n);
}

bool Addon_KeyDown(KeyType, void*) { return false; }
void Addon_RumbleStart(u32, void*) {}
void Addon_RumbleStop(void*) {}
float Addon_MotionQuery(MotionQueryType, void*) { return 0.f; }

DynamicLibrary* DynamicLibrary_Load(const char* lib) {
    return static_cast<DynamicLibrary*>(dlopen(lib, RTLD_NOW | RTLD_LOCAL));
}
void DynamicLibrary_Unload(DynamicLibrary* lib) {
    dlclose(lib);
}
void* DynamicLibrary_LoadFunction(DynamicLibrary* lib, const char* name) {
    return dlsym(lib, name);
}

} // namespace melonDS::Platform
