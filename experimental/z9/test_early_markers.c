#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#define WIDTH 320u
#define HEIGHT 360u
#define SIZE (WIDTH * HEIGHT * 3u)
uint8_t host_region[SIZE + 2];
unsigned char iso_font[256 * 16];
void _doprnt(const char *f, va_list *a, void (*out)(char), int n)
{ (void)f; (void)a; (void)out; (void)n; }
void sweet_early_mark(unsigned int, const char *);
void sweet_early_putc(char);

int main(void)
{
    memset(host_region, 0, sizeof(host_region));
    host_region[0] = host_region[SIZE + 1] = 0x5a;
    for (unsigned stage = 0; stage <= 20; stage++) sweet_early_mark(stage, "");
    /* Wrap the text console repeatedly; the bottom strip must survive. */
    for (unsigned i = 0; i < 200; i++) {
        sweet_early_putc('X');
        sweet_early_putc('\n');
    }
    for (unsigned stage = 0; stage <= 20; stage++) {
        unsigned x = stage * 15 + 7, y = HEIGHT - 4;
        assert(host_region[1 + y * WIDTH * 3 + x * 3 + 1] == 0xff);
    }
    assert(host_region[0] == 0x5a && host_region[SIZE + 1] == 0x5a);
    puts("PASS: all 21 Z9 markers survive text wrapping within framebuffer bounds");
    return 0;
}
