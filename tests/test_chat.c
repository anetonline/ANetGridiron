/* A lobby message that gets no answer is sent again, as the same message: the hub takes it once. */
#include "scorehub.h"
static char *lobby(const char *url, const char *body, const char *sig, long *status);
#define hub_http lobby
#include "../src/chat.c"
#undef hub_http
#include <assert.h>
static char s_event[40]; static int s_asked, s_got, s_same = 1;
static char *lobby(const char *url, const char *body, const char *sig, long *status)
{
    const char *e = strstr(body, "\"event\":\"");
    (void)url; (void)sig;
    if (e) {
        char v[40]; snprintf(v, sizeof v, "%.32s", e + 9); s_asked++;
        if (s_event[0] && strcmp(v, s_event)) s_same = 0;
        snprintf(s_event, sizeof s_event, "%s", v);
        if (s_asked <= 2) { *status = 0; return NULL; }              /* away */
        if (s_asked == 3) { *status = 502; return strdup("bad gateway"); }
        s_got++;
    }
    *status = 200; return strdup("{\"players\":1,\"bbses\":1,\"chatting\":1,\"cursor\":1,\"lines\":[]}");
}
int main(void)
{
    int i;
    FILE *f = fopen("hub/sync.json", "w"); assert(f);
    fprintf(f, "{\"url\": \"http://127.0.0.1:9\", \"bbs\": \"Test\", \"secret\": \"0123456789012345678901234567890123456789\"}\n"); fclose(f);
    assert(chat_start("Tester")); assert(chat_send("hello"));
    for (i = 0; i < 300 && !s_got; i++) nap(100);
    nap(1500); chat_stop();
    printf("asked %d, taken %d\n", s_asked, s_got); assert(s_asked == 4 && s_got == 1 && s_same);
    puts("chat: all right"); return 0;
}
