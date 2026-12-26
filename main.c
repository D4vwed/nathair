#ifdef _WIN32
    #include <windows.h>
    #define SLEEP_MS(ms) Sleep(ms)
#else
    #define _DEFAULT_SOURCE
    #include <time.h>
    #define SLEEP_MS(ms) do { \
        struct timespec ts = { .tv_sec = (ms) / 1000, .tv_nsec = ((ms) % 1000) * 1000000L }; \
        nanosleep(&ts, NULL); \
    } while (0)
#endif

#include <raylib.h>
#include <stdio.h>
#include <string.h>

#define MAX_FRAMES 1024

static const char* PLAYLIST_DIR = "audio";
float global_frames[MAX_FRAMES] = { 0 };
size_t global_count = 0;

void drawWaveform(const float *samples, size_t count, int canvasWidth, int canvasHeight) {
    for (int y = 0; y < canvasHeight; y++) {
        for (int x = 0; x < canvasWidth; x++) {
            size_t index = (size_t) x * count / canvasWidth;

            int sampleY = (int)((1.0f - samples[index]) * (canvasHeight - 1) / 2.0f);
            if (sampleY < 0) sampleY = 0;
            if (sampleY >= canvasHeight) sampleY = canvasHeight - 1;

            if (y == sampleY) fputs("█", stdout);
            else if (y == canvasHeight / 2) putchar('-');
            else putchar(' ');
        }
        putchar('\n');
    }
}

static void framesCallback(void *frames, unsigned int frameCount) {
    float* in = frames;
    for (unsigned int i = 0; i < frameCount; i+=2) {
        float mono = (in[i * 2] + in[i * 2 + 1]) * 0.5f;

        if (global_count < MAX_FRAMES) {
            global_frames[global_count++] = mono;
        } else {
            memmove(global_frames,
                    global_frames + 1,
                    (MAX_FRAMES - 1) * sizeof(float));

            global_frames[MAX_FRAMES - 1] = mono;
        }
    }
}

void printTimestamp(int currentDuration, int totalDuration, const char* title) {
    int minutes = (int) currentDuration / 60;
    int seconds = (int) currentDuration % 60;

    int totalMinutes = (int) totalDuration / 60;
    int totalSeconds = (int) totalDuration % 60;

    printf("\r[%02d:%02d / %02d:%02d] %s\n", minutes, seconds, totalMinutes, totalSeconds, title);
}

int main(void) {
    SetTraceLogLevel(LOG_NONE);

    FilePathList playlist = LoadDirectoryFilesEx(PLAYLIST_DIR, ".wav;.ogg", false);
    if (playlist.count == 0) {
        fprintf(stderr, "ERROR: Playlist %s is either empty or not found...", PLAYLIST_DIR);
        return 1;
    }

    InitAudioDevice();
    SetRandomSeed((unsigned int)time(NULL));
    int* shufflePlaylistIndex = LoadRandomSequence(playlist.count, 0, playlist.count - 1);

    for (size_t i = 0; i < playlist.count; i++) {
        char* path = playlist.paths[shufflePlaylistIndex[i]];
        printf("\rPlaying %s...\n", path);
        Music music = LoadMusicStream(path);
        music.looping = false;

        AttachAudioStreamProcessor(music.stream, framesCallback);

        PlayMusicStream(music);

        float totalDuration = GetMusicTimeLength(music);
        float currentDuration = 0.0f;
        float displayDuration = 0.0f;

        printf("\033[2J");
        while (IsMusicStreamPlaying(music)) {
            UpdateMusicStream(music);
            printf("\033[H");

            if (displayDuration > currentDuration) break;

            printTimestamp(currentDuration, totalDuration, path);
            drawWaveform(global_frames, global_count, 96, 32);

            fflush(stdout);
                        
            totalDuration = GetMusicTimeLength(music);
            currentDuration = GetMusicTimePlayed(music);
            SLEEP_MS(10);
        }
        SLEEP_MS(5000);

        UnloadMusicStream(music);
    }

    CloseAudioDevice();
    UnloadDirectoryFiles(playlist);

    return 0;
}
