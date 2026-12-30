#include <stdlib.h>
#include <time.h>
#include <raylib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <complex.h>

#define MAX_FRAMES 1024

static const char* PLAYLIST_DIR = "audio";
static const int SCREEN_WIDTH = 1200;
static const int SCREEN_HEIGHT = 800;

float global_frames[MAX_FRAMES] = { 0 };
float global_max = 0;
size_t global_count = 0;

typedef void (*Callback)(void *frames, unsigned int frameCount);

typedef enum VisualizationMode { VISUALIZATION_AMPLITUDE, VISUALIZATION_FFT } VisualizationMode;

typedef struct Player {
    FilePathList playlist;
    int* shuffledIndices;
    int currentIndex;

    char* currentTrackPath;
    Music currentTrack;

    Callback callback;

    float currentTrackElapsed;
    float currentTrackDuration;
} Player;

typedef struct Options {
    Color accentColor;
    Color backgroundColor;
    VisualizationMode mode;    
} Options;

int ParseArgs(int argc, char** argv, Options* options);

void DrawWaveformSingle(const float *samples, size_t count, int canvasWidth, int canvasHeight, Color color);
void DrawWaveformHalf(const float *samples, size_t count, int canvasWidth, int canvasHeight, Color color);
static void AmplitudeCallback(void *frames, unsigned int frameCount);
static void FFTCallback(void *frames, unsigned int frameCount);
static void FFT(float complex *buf, float complex *out, size_t n, size_t step);
static const char *FormatTimestamp(int currentDuration, int totalDuration, const char* title);

int LoadPlaylist(Player* player);
void LoadTrack(Player* player);
void UnloadTrack(Player* player);


int main(int argc, char** argv) {
    Options options = {0};
    ParseArgs(argc, argv, &options);

    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "nathair");
    SetTargetFPS(30);

    Player player = (Player) {0};

    switch (options.mode) {
        case VISUALIZATION_AMPLITUDE:
            player.callback = AmplitudeCallback;
            break;
        case VISUALIZATION_FFT:
            player.callback = FFTCallback;
            break;
        default:
            fprintf(stderr, "Unknown VISUALIZATION_MODE entered...");
            return 1;
    }

    LoadPlaylist(&player);

    InitAudioDevice();
    SetRandomSeed((unsigned int)time(NULL));

    LoadTrack(&player);

    while (!WindowShouldClose()) {
        if (!IsMusicStreamPlaying(player.currentTrack) && player.currentTrackElapsed > player.currentTrackDuration) {
            UnloadTrack(&player);

            size_t nextIndex = player.currentIndex++;
            if (nextIndex >= player.playlist.count) player.currentIndex = 0;

            LoadTrack(&player);
        }
                    
        UpdateMusicStream(player.currentTrack);
        player.currentTrackElapsed = GetMusicTimePlayed(player.currentTrack);
        
        int screenWidth = GetScreenWidth();
        int screenHeight = GetScreenHeight();

        const char *timestamp = FormatTimestamp(
            player.currentTrackElapsed, 
            player.currentTrackDuration, 
            player.currentTrackPath
        );

        int fontSize = 20;
        int textWidth = MeasureText(timestamp, fontSize);

        bool ctrlDown = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);

        if (IsKeyDown(KEY_Q)) break;
        else if (ctrlDown && IsKeyPressed(KEY_LEFT)) {
            UnloadTrack(&player);
            int nextIndex = player.currentIndex--;
            if (nextIndex < 0) player.currentIndex = player.playlist.count;
            LoadTrack(&player);
        }
        else if (ctrlDown && IsKeyPressed(KEY_RIGHT)) {
            UnloadTrack(&player);
            size_t nextIndex = player.currentIndex++;
            if (nextIndex >= player.playlist.count) player.currentIndex = 0;
            LoadTrack(&player);
        }
        else if (IsKeyPressed(KEY_LEFT)) {
            float targetPosition = fmaxf(player.currentTrackElapsed - 5.0f, 0.0f);
            SeekMusicStream(player.currentTrack, targetPosition);
        }
        else if (IsKeyPressed(KEY_RIGHT)) {
            float targetPosition = fminf(player.currentTrackElapsed + 5.0f, player.currentTrackDuration);

            if (targetPosition >= player.currentTrackDuration) {
                UnloadTrack(&player);
                int nextIndex = player.currentIndex++;
                if (nextIndex >= player.playlist.count) player.currentIndex = 0;
                LoadTrack(&player);
            } else {
                SeekMusicStream(player.currentTrack, targetPosition);
            }
        }
        else if (IsKeyPressed(KEY_SPACE)) {
            if (IsMusicStreamPlaying(player.currentTrack)) PauseMusicStream(player.currentTrack);
            else ResumeMusicStream(player.currentTrack);
        }

        BeginDrawing();
            ClearBackground(options.backgroundColor);

            switch (options.mode) {
                case VISUALIZATION_AMPLITUDE:
                    DrawWaveformSingle(global_frames, global_count, screenWidth, screenHeight, options.accentColor);
                    break;
                case VISUALIZATION_FFT:
                    DrawWaveformHalf(global_frames, global_count, screenWidth, screenHeight, options.accentColor);
                    break;
            }

            DrawText(timestamp, (screenWidth - textWidth) / 2, screenHeight - fontSize - 20, fontSize, options.accentColor);
        EndDrawing();
    }


    CloseAudioDevice();
    UnloadDirectoryFiles(player.playlist);
    UnloadRandomSequence(player.shuffledIndices);
    CloseWindow();
    
    return 0;
}

int ParseHexString(const char* in, Color* out) {
    if (!in || !out) return 1;

    char *end;
    unsigned long hex = strtoul(in, &end, 16);

    if (end == in || *end != '\0' || hex == 0) return 1;

    *out = GetColor(hex);

    return 0;
}

int ParseArgs(int argc, char** argv, Options* options) {
    for (int i = 0; i < argc; i++) {
        if (strcmp("-b", argv[i]) == 0 || strcmp("--background", argv[i]) == 0) {
            if (i + 1 > argc) { 
                fprintf(stderr, "Missing value for -b/--background\n");
                return 1;
            }
            const char *value = argv[++i];
            if (ParseHexString(value, &options->backgroundColor) != 0) {
                fprintf(stderr, "Invalid value '%s' for -b/--background\n", argv[i]);
            }
        }
        else if (strcmp("-a", argv[i]) == 0 || strcmp("--accent", argv[i]) == 0) {
            if (i + 1 > argc) { 
                fprintf(stderr, "Missing value for -a/--accent\n");
                return 1;
            }
            const char *value = argv[++i];
            if (ParseHexString(value, &options->accentColor) != 0) {
                fprintf(stderr, "Invalid value '%s' for -a/--accent\n", argv[i]);
            }
        }
        else if (strcmp("-m", argv[i]) == 0 || strcmp("--mode", argv[i]) == 0) {
            if (i + 1 > argc) { 
                fprintf(stderr, "Missing value for -m/--mode\n");
                return 1;
            }
            const char* value = argv[++i];

            if (strcmp(value, "amplitude") == 0) {
                options->mode = VISUALIZATION_AMPLITUDE;
            }
            else if (strcmp(value, "fft") == 0) {
                options->mode = VISUALIZATION_FFT;
            }
            else {
                fprintf(stderr, "Invalid value '%s' for -m/--mode\n", argv[i]);
            }
        }
    }

    return 0;
}

void DrawWaveformSingle(const float *samples, size_t count, int canvasWidth, int canvasHeight, Color color) {
    if (samples == NULL || count == 0) return;

    float centerY = canvasHeight / 2.0f;
    const float scale = (canvasHeight - 1) / 2.0f;
    
    for (int x = 0; x < canvasWidth; x++) {
        size_t index = (size_t) x * count / canvasWidth;

        const float sample = samples[index];
        float sampleY = centerY - sample * scale;

        if (sampleY < 0) sampleY = 0;
        if (sampleY >= canvasHeight) sampleY = canvasHeight - 1;

        Vector2 position, size;
        if (sampleY > centerY) {
            position = (Vector2){.x = x, .y = centerY};
            size = (Vector2){.x = 2, .y = sampleY - centerY};
        } else {
            position = (Vector2){.x = x, .y = sampleY};
            size = (Vector2){.x = 2, .y = centerY - sampleY};
        }
        DrawRectangleV(position, size, color);
    }

    DrawLine(0, canvasHeight / 2, canvasWidth, canvasHeight / 2, color);
}

void DrawWaveformHalf(const float *samples, size_t count, int canvasWidth, int canvasHeight, Color color) {
    if (samples == NULL || count == 0) return;

    const float scale = (canvasHeight - 1) / global_max;
    const float barSize = (float) canvasWidth / count;

    for (int x = 0; x < canvasWidth; x++) {
        size_t index = (size_t) x * count / canvasWidth;

        float sampleY = log1pf(samples[index] * 8.0f) / log1pf(8.0f) * scale;

        if (sampleY < 0) sampleY = 0;
        if (sampleY >= canvasHeight) sampleY = canvasHeight - 1;

        DrawRectangleV((Vector2){.x = x, .y = canvasHeight - sampleY}, (Vector2){.x = barSize, .y = sampleY}, color);
    }
}

static void AmplitudeCallback(void *frames, unsigned int frameCount) {
    float* in = frames;
    for (unsigned int i = 0; i < frameCount; i+=2) {
        float mono = (in[i * 2] + in[i * 2 + 1]) * 0.5f;

        if (global_count < MAX_FRAMES) {
            global_frames[global_count++] = mono;
        } else {
            memmove(global_frames, global_frames + 1, (MAX_FRAMES - 1) * sizeof(float));

            global_frames[MAX_FRAMES - 1] = mono;
        }
    }
}

static void FFTCallback(void *frames, unsigned int frameCount) {
    float *in = frames;

    float complex fft_buf[frameCount];
    float complex fft_tmp[frameCount];

    for (size_t i = 0; i < frameCount; i++) {
        fft_buf[i] = (in[i * 2] + in[i * 2 + 1]) * 0.5f;
        fft_tmp[i] = fft_buf[i];
    }

    FFT(fft_buf, fft_tmp, frameCount, 1);

    for (size_t i = 0; i < frameCount / 2; i++) {
        float abs = cabsf(fft_buf[i]) / frameCount;
        global_frames[i] = (abs + global_frames[i]) / 2;
        global_max = fmaxf(global_max, global_frames[i]);
    }

    global_count = frameCount / 2;
}

static void FFT(float complex *in, float complex *out, size_t n, size_t step) {
    if (step < n) {
        FFT(out, in, n, step * 2);
        FFT(out + step, in + step, n, step * 2);

        const float pi = 4.0f * atanf(1.0f);

        for (size_t i = 0; i < n; i += 2 * step) {
            float complex t = cexpf(-I * pi * (float)i / (float)n) * out[i + step];

            in[i / 2] = out[i] + t;
            in[(i + n) / 2] = out[i] - t;
        }
    }
}

static const char *FormatTimestamp(int currentDuration, int totalDuration, const char* title) {
    return TextFormat(
        "[%02d:%02d / %02d:%02d] - %s",
        currentDuration / 60,
        currentDuration % 60,
        totalDuration / 60,
        totalDuration % 60,
        title     
    );
}

int LoadPlaylist(Player* player) {
    FilePathList* playlist = &player->playlist;
    *playlist = LoadDirectoryFilesEx(PLAYLIST_DIR, ".wav;.ogg", false);

    player->shuffledIndices = LoadRandomSequence(playlist->count, 0, playlist->count - 1);
    player->currentIndex = 0;

    if (playlist->count == 0) {
        fprintf(stderr, "ERROR: Playlist %s is either empty or not found...", PLAYLIST_DIR);
        return 1;
    }

    return 0;
}

void LoadTrack(Player* player) {
    int index = player->shuffledIndices[player->currentIndex];
    
    char* path = player->playlist.paths[index];
    player->currentTrackPath = path;

    Music* track = &player->currentTrack;
    *track = LoadMusicStream(path);
    track->looping = false;

    AttachAudioStreamProcessor(track->stream, player->callback);

    PlayMusicStream(*track);

    player->currentTrackElapsed = 0.0f;
    player->currentTrackDuration = GetMusicTimeLength(*track);
}

void UnloadTrack(Player* player) {
    DetachAudioStreamProcessor(player->currentTrack.stream, player->callback);
    UnloadMusicStream(player->currentTrack);
}