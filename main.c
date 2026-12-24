#define _DEFAULT_SOURCE

#include <raylib.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>

static const char* PLAYLIST_DIR = "audio";

void print_timestamp(int currentDuration, int totalDuration, const char* title) {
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
    int musicCount = playlist.count;
    if (musicCount == 0) {
        fprintf(stderr, "ERROR: Playlist %s is either empty or not found...", PLAYLIST_DIR);
    }

    InitAudioDevice();

    for (int i = 0; i < musicCount; i++) {
        printf("\rPlaying %s...\n", playlist.paths[i]);
        Music music = LoadMusicStream(playlist.paths[i]);
        music.looping = false;

        PlayMusicStream(music);

        float totalDuration = GetMusicTimeLength(music);
        float currentDuration = 0.0f;
        float displayDuration = 0.0f;

        while (IsMusicStreamPlaying(music)) {
            UpdateMusicStream(music);

            if (displayDuration > currentDuration) break;

            if (currentDuration - displayDuration > 1) {
                print_timestamp(currentDuration, totalDuration, playlist.paths[i]);
                displayDuration = currentDuration;
            }
            
            totalDuration = GetMusicTimeLength(music);
            currentDuration = GetMusicTimePlayed(music);
            nanosleep(&(struct timespec){ .tv_nsec = 10000000 }, NULL);
        }
        nanosleep(&(struct timespec){ .tv_sec = 5 }, NULL);

        UnloadMusicStream(music);
    }

    CloseAudioDevice();
    UnloadDirectoryFiles(playlist);

    return 0;
}
