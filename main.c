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


static const char* PLAYLIST_DIR = "audio";

void printTimestamp(int currentDuration, int totalDuration, const char* title) {
    int minutes = (int) currentDuration / 60;
    int seconds = (int) currentDuration % 60;

    int totalMinutes = (int) totalDuration / 60;
    int totalSeconds = (int) totalDuration % 60;

    printf("\r\033[K[%02d:%02d / %02d:%02d] %s", minutes, seconds, totalMinutes, totalSeconds, title);
    fflush(stdout);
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

        PlayMusicStream(music);

        float totalDuration = GetMusicTimeLength(music);
        float currentDuration = 0.0f;
        float displayDuration = 0.0f;

        while (IsMusicStreamPlaying(music)) {
            UpdateMusicStream(music);

            if (displayDuration > currentDuration) break;

            if (currentDuration - displayDuration > 1) {
                printTimestamp(currentDuration, totalDuration, path);
                displayDuration = currentDuration;
            }
            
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
