/* What an update is decided by: versions, checksums, and what GitHub says of a release, also
 * when it is cut off or damaged. And the box that asks, played with buttons and fingers.
 *
 * usage: update_check [EMPTY_FOLDER]
 * With a folder, writes pictures of the box there. */
#include "game/colors.h"
#include "game/title.h"
#include "game/updatebox.h"
#include "platform/release.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

enum { GUARD = 0xEE, EDGE = 256 };

static struct { uint8_t before[EDGE]; Color view[VIEW_H][VIEW_W]; uint8_t after[EDGE]; } p;
static const char *folder;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s\n", what);
    problems++;
}

static void check_versions(void) {
    static const char *const rising[] = { "0.1", "v0.1.1", "0.2", "v0.9", "0.10", "0.10.1", "v0.99", "0.100", "1.0", "1.0.1" };
    int order;
    for (size_t i = 0; i < SDL_arraysize(rising); i++)
        for (size_t k = 0; k < SDL_arraysize(rising); k++)
            check(version_compare(rising[i], rising[k], &order) && (order > 0) == (i > k) && (order < 0) == (i < k), rising[i]);
    check(version_compare("0.2", "0.2.0", &order) && order == 0, "a part that isn't there is zero");
    static const char *const odd[] = { "", "v", "0.", ".2", "0.2.", "0.2-beta", "0.2 ", "latest", "0.2.3.4", "-1.2", "0.99999999999999999999", "vv0.2", "00000000000000000000000.2" };
    for (size_t i = 0; i < SDL_arraysize(odd); i++) check(!version_compare(odd[i], "0.1", &order) && !version_compare("0.1", odd[i], &order), odd[i]);
}

static void check_sum(const char *text, int times, const char *want) {
    Sha256 s;
    uint8_t sum[SHA256_SIZE];
    char hex[SHA256_SIZE * 2 + 1];
    sha256_begin(&s);
    for (int i = 0; i < times; i++) sha256_add(&s, text, strlen(text));
    sha256_end(&s, sum);
    for (int i = 0; i < SHA256_SIZE; i++) snprintf(hex + i * 2, 3, "%02x", sum[i]);
    check(strcmp(hex, want) == 0, "a checksum");
}

/* The examples of FIPS 180-4. */
static void check_sums(void) {
    check_sum("", 1, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    check_sum("abc", 1, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    check_sum("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 1, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    check_sum("a", 1000000, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

#define SUM "8ff689448ef41a03171c6ee295e08b877124c398ac55042667fed4d33ef4b377"
#define PLACE "https://github.com/o/r/releases/download/"
#define ASSET(name, state, size, digest, place) \
    "{\"url\":\"x\",\"id\":9,\"name\":\"" name "\",\"uploader\":{\"name\":\"no\",\"size\":1,\"list\":[1,[],{}]},\"state\":\"" state "\",\"size\":" size ",\"digest\":" digest ",\"browser_download_url\":\"" place "\"}"
#define ANSWER(tag, assets) "{\"body\":\"it says \\\"tag_name\\\":\\\"v9.9\\\", \\\\\",\"author\":{\"tag_name\":\"v8.8\"},\"tag_name\":\"" tag "\",\"draft\":false, \"assets\": [" assets "] ,\"x\":null,\"y\":-1.5e+3}"
#define GOOD ASSET("Game-Windows-x64.zip", "uploaded", "1234", "\"sha256:" SUM "\"", PLACE "v0.7/Game-Windows-x64.zip")

static bool reads(const char *json, Release *r) { return release_read(json, "-Windows-x64.zip", PLACE, r); }

static void check_answers(void) {
    Release r = { 0 };
    static const char whole[] = ANSWER("v0.7", ASSET("Game.apk", "uploaded", "5", "null", PLACE "b") "," GOOD);
    check(reads(whole, &r) && strcmp(r.version, "0.7") == 0 && r.size == 1234 && strcmp(r.url, PLACE "v0.7/Game-Windows-x64.zip") == 0 && r.sha256[0] == 0x8f && r.sha256[31] == 0x77, "a good answer");
    static const char *const bad[] = {
        "", "null", "[]", "{}", "{\"message\":\"API rate limit exceeded\"}", "<html>Sign in to this network</html>",
        ANSWER("v0.7", ""), ANSWER("latest", GOOD), ANSWER("v0.7", ASSET("Game-Linux.AppImage", "uploaded", "5", "\"sha256:" SUM "\"", PLACE "b")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "starter", "1234", "\"sha256:" SUM "\"", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "0", "\"sha256:" SUM "\"", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "99999999999", "\"sha256:" SUM "\"", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "1234", "null", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "1234", "\"sha256:abcd\"", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "1234", "\"md5:" SUM "\"", PLACE "a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "1234", "\"sha256:" SUM "\"", "https://github.com/other/r/releases/download/a")),
        ANSWER("v0.7", ASSET("Game-Windows-x64.zip", "uploaded", "1234", "\"sha256:" SUM "\"", "http://github.com/o/r/releases/download/a")),
    };
    for (size_t i = 0; i < SDL_arraysize(bad); i++) check(!reads(bad[i], &r), bad[i]);
    static char cut[sizeof whole];
    for (size_t n = 0; n < sizeof whole - 1; n++) {
        memcpy(cut, whole, n);
        cut[n] = 0;
        check(!reads(cut, &r), "an answer that was cut off");
    }
    Uint64 seed = 1;
    for (int i = 0; i < 200000; i++) { /* it must only come to an end */
        memcpy(cut, whole, sizeof whole);
        for (int k = 0; k <= i % 4; k++) cut[SDL_rand_r(&seed, sizeof whole - 1)] = "\"\\{}[],:0a"[SDL_rand_r(&seed, 10)];
        reads(cut, &r);
    }
    static char deep[100001];
    memset(deep, '[', sizeof deep - 1);
    memcpy(deep, "{\"a\":", 5);
    check(!reads(deep, &r), "a very deep one");
}

/* ---- the box ---- */

static Game g;
static UpdateBox b;

static void draw(const char *name) {
    memset(&p, GUARD, sizeof p);
    render_title_scene(0, p.view);
    render_updatebox(&b, p.view);
    for (int i = 0; i < EDGE; i++) check(p.before[i] == GUARD && p.after[i] == GUARD, "it draws outside the picture");
    if (!folder) return;
    static uint32_t pixels[VIEW_H][VIEW_W];
    char path[600];
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) pixels[y][x] = color_rgb(p.view[y][x]);
    snprintf(path, sizeof path, "%s/%s.png", folder, name);
    SDL_Surface *s = SDL_CreateSurfaceFrom(VIEW_W, VIEW_H, SDL_PIXELFORMAT_XRGB8888, pixels, VIEW_W * 4);
    check(s && SDL_SavePNG(s, path), path);
    SDL_DestroySurface(s);
}

static UpdateBoxAsk wait(void) {
    UpdateBoxAsk ask = BOX_NOTHING;
    for (int i = 0; i < 40; i++) ask |= updatebox_step(&b, &g, 0);
    return ask;
}

static UpdateBoxAsk press(uint8_t buttons) {
    const UpdateBoxAsk ask = updatebox_step(&b, &g, buttons);
    updatebox_step(&b, &g, 0);
    return ask;
}

static void check_box(void) {
    updatebox_open(&b, "0.99", "0.100", false);
    check(press(BTN_START) == BOX_NOTHING && press(BTN_A) == BOX_NOTHING && b.open, "a button meant for the title does not answer");
    check(wait() == BOX_NOTHING && b.open && !b.no, "it waits, on Yes");
    draw("ask");
    check(press(BTN_A) == BOX_UPDATE && b.open, "and that is yes");
    updatebox_open(&b, "0.2", "0.3", true);
    wait();
    press(BTN_RIGHT);
    check(b.no && g.effect == SOUND_MOVE, "right goes to No");
    draw("ask-android");
    check(press(BTN_START) == BOX_CLOSED && !b.open, "and that is no");
    updatebox_open(&b, "0.2", "0.3", false);
    wait();
    check(press(BTN_B) == BOX_CLOSED && !b.open, "B is no");
    updatebox_open(&b, "0.2", "0.3", false);
    check(updatebox_tap(&b, 70, 148) == BOX_NOTHING, "a finger may be too early as well");
    wait();
    check(updatebox_tap(&b, 128, 20) == BOX_NOTHING && b.open, "a finger beside it does nothing");
    check(updatebox_tap(&b, 70, 148) == BOX_UPDATE, "on Yes");
    check(updatebox_tap(&b, 170, 148) == BOX_CLOSED && !b.open, "on Not now");
    updatebox_open(&b, "0.2", "0.3", false);
    updatebox_show(&b, BOX_LOAD);
    wait();
    for (b.percent = 0; b.percent <= 100; b.percent += 10) draw(b.percent == 40 ? "load" : "load-other");
    check(press(BTN_A | BTN_START) == BOX_NOTHING && press(BTN_B) == BOX_CLOSED, "only B stops the download");
    updatebox_open(&b, "0.2", "0.3", true);
    updatebox_show(&b, BOX_CONFIRM);
    wait();
    draw("confirm");
    check(press(BTN_A) == BOX_NOTHING && press(BTN_B) == BOX_CLOSED, "nor is there more to say before Android asks");
    updatebox_open(&b, "0.2", "0.3", false);
    updatebox_show(&b, BOX_FAILED);
    b.problem = "The old files can't be replaced. Is the game open twice?";
    wait();
    draw("failed");
    check(press(BTN_A) == BOX_CLOSED, "what failed goes away");
    updatebox_open(&b, "0.100", NULL, false);
    check(b.page == BOX_CHECK && updatebox_hurries(&b), "asked for, it looks first, long enough to be read");
    draw("check-first");
    wait();
    draw("check");
    check(press(BTN_A | BTN_START) == BOX_NOTHING && b.open && updatebox_hurries(&b), "and has nothing to confirm");
    wait();
    check(!updatebox_hurries(&b), "but not for ever");
    check(press(BTN_B) == BOX_CLOSED && !b.open, "B stops looking");
    static const struct { UpdateBoxPage page; const char *name; } said[] = { { BOX_NEWEST, "newest" }, { BOX_NO_ANSWER, "no-answer" }, { BOX_ELSEWHERE, "elsewhere" } };
    for (size_t i = 0; i < SDL_arraysize(said); i++) {
        updatebox_open(&b, "0.100", "0.101", false);
        updatebox_show(&b, said[i].page);
        check(press(BTN_A) == BOX_NOTHING, "not before he can read it");
        wait();
        draw(said[i].name);
        check(press(i == 1 ? BTN_B : BTN_A) == BOX_CLOSED && !b.open, "read, it goes away");
        updatebox_open(&b, "0.100", "0.101", false);
        updatebox_show(&b, said[i].page);
        wait();
        check(updatebox_tap(&b, 128, 154) == BOX_CLOSED, "by finger too");
    }
}

int main(int argc, char **argv) {
    folder = argc > 1 ? argv[1] : NULL;
    check_versions();
    check_sums();
    check_answers();
    check_box();
    printf("%d problems\n", problems);
    return problems > 0;
}
