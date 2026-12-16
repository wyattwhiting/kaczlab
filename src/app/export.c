/* --save: render a movie by piping frames to ffmpeg. */
#include "app/app.h"

/* ------------------------------------------------------------------ movie export */
static void timeline(int f, int N, int fps)
{
    double t = (double)f / fps, D = (double)N / fps, t1 = 0.27 * D;
    if (!playing) play();
    int top = NSPEEDS - 1, one = SPEED_ONE;
    speed_idx = t < t1 ? one : (int)fmin(top, one + 1 + (int)((t - t1) / fmax(1e-9, 0.62 * D) * (top - one)));
}

int save_movie(void)
{
    int W = A.W, H = A.H, fps = A.fps, N = (int)lround(A.duration * fps);
    if (A.demo && !A.duration_set) N = (int)lround(demo_length() * fps);
    char cmd[1024];
    snprintf(cmd, sizeof cmd,
             "ffmpeg -v error -y -f rawvideo -pix_fmt rgba -s %dx%d -r %d -i - -c:v libx264 -pix_fmt yuv420p "
             "-preset veryfast -crf 21 -movflags +faststart '%s'", W, H, fps, A.save);
    FILE *ff = popen(cmd, "w");
    if (!ff) { fprintf(stderr, "Saving a movie needs ffmpeg on PATH.\n"); return 1; }
    printf("Rendering %d frames (%.0f s at %d fps) ...\n", N, (double)N / fps, fps);
    for (int f = 0; f < N; f++) {
        if (A.demo) { layout(); demo_frame((double)f / fps); handle_input(); }   /* the scripted tour */
        else timeline(f, N, fps);
        tick(1.0 / fps);
        frame();
        rlDrawRenderBatchActive();
        unsigned char *px = rlReadScreenPixels(GetRenderWidth(), GetRenderHeight());
        if (GetRenderWidth() == W && GetRenderHeight() == H) fwrite(px, 1, (size_t)W * H * 4, ff);
        else {
            Image im = { px, GetRenderWidth(), GetRenderHeight(), 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
            Image c = ImageCopy(im);
            ImageResize(&c, W, H);
            fwrite(c.data, 1, (size_t)W * H * 4, ff);
            UnloadImage(c);
        }
        RL_FREE(px);
        EndDrawing();
        if (f % 60 == 0 || f == N - 1) { printf("\r  %5.1f%%", 100.0 * (f + 1) / N); fflush(stdout); }
    }
    int rc = pclose(ff);
    printf("\nSaved %s\n", A.save);
    return rc != 0;
}
