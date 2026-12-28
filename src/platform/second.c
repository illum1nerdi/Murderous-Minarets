#include "second.h"

#include <SDL3/SDL.h>

#ifdef SDL_PLATFORM_ANDROID

#include <jni.h>

#include "game/colors.h"

static SDL_AtomicInt kind;
static bool shown;
static uint8_t last[VIEW_H][VIEW_W];

/* SecondScreen says what there is, at the start and when it changes. */
JNIEXPORT void JNICALL Java_io_github_illum1nerdi_murderousminarets_SecondScreen_found(JNIEnv *env, jclass self, jint what) {
    (void)env, (void)self;
    SDL_SetAtomicInt(&kind, what);
}

SecondKind second_there(void) { return (SecondKind)SDL_GetAtomicInt(&kind); }

/* No lines hide it. */
static void send(const uint8_t *view, int lines) {
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = env ? SDL_GetAndroidActivity() : NULL;
    if (!activity || (*env)->PushLocalFrame(env, 4) < 0) return;
    jmethodID method = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, activity), "showSecond", "([II)V");
    jintArray dots = method && lines ? (*env)->NewIntArray(env, lines * VIEW_W) : NULL;
    for (int y = 0; dots && y < lines; y++) {
        jint row[VIEW_W];
        for (int x = 0; x < VIEW_W; x++) row[x] = (jint)(0xFF000000u | nes_color[view[y * VIEW_W + x] & 63]);
        (*env)->SetIntArrayRegion(env, dots, y * VIEW_W, VIEW_W, row);
    }
    if (method && (dots || !lines)) (*env)->CallVoidMethod(env, activity, method, dots, (jint)VIEW_W);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
    (*env)->DeleteLocalRef(env, activity);
}

void second_show(uint8_t view[VIEW_H][VIEW_W], int first_line) {
    if (shown && SDL_memcmp(last, view, sizeof last) == 0) return;
    SDL_memcpy(last, view, sizeof last);
    shown = true;
    send(view[first_line], VIEW_H - first_line);
}

void second_hide(void) {
    if (!shown) return;
    shown = false;
    send(NULL, 0);
}

#else

SecondKind second_there(void) { return SECOND_NONE; }
void second_show(uint8_t view[VIEW_H][VIEW_W], int first_line) { (void)view, (void)first_line; }
void second_hide(void) {}

#endif
