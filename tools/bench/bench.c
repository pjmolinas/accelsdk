// bench.c - measures on the RP2040 how long each frame takes. Prints the result on UART0.
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "accel.h"
#include "script.h"
#include "bench_config.h"          // BENCH_FRAMES and BENCH_SCRIPT, written by tools/accel

static uint8_t win[2][WIN_SIZE] __attribute__((aligned(4)));

static struct { const char *name; uint64_t total; } mark[24];
static int marks;
static uint64_t mark_time;
void accel_mark(const char *name) {
    uint64_t now = time_us_64();
    int i = 0;
    while (i < marks && strcmp(mark[i].name, name)) i++;
    if (i == marks && marks < 24) mark[marks++].name = name;
    if (i < marks) mark[i].total += now - mark_time;
    mark_time = time_us_64();
}

int main(void) {
    stdio_uart_init();
    accel_game.init();
    uint64_t total_update = 0, total_render = 0;
    uint32_t worst = 0;
    int worst_frame = 0;
    for (int n = 0; n < BENCH_FRAMES; n++) {
        AccelInput in = { .key = 0xFF, .fps = 60 };
        script_input(BENCH_SCRIPT, n, &in);
        uint64_t t0 = time_us_64();
        accel_game.update(&in, 1.0f / 60);
        uint64_t t1 = time_us_64();
        mark_time = t1;
        accel_game.render(win[n & 1]);
        uint64_t t2 = time_us_64();
        total_update += t1 - t0;
        total_render += t2 - t1;
        if (t2 - t0 > worst) { worst = (uint32_t)(t2 - t0); worst_frame = n; }
    }
    printf("BENCH hz=%lu update=%lu render=%lu worst=%lu frame=%d\n", (unsigned long)clock_get_hz(clk_sys),
           (unsigned long)(total_update / BENCH_FRAMES), (unsigned long)(total_render / BENCH_FRAMES),
           (unsigned long)worst, worst_frame);
    for (int i = 0; i < marks; i++)
        printf("MARK us=%lu %s\n", (unsigned long)(mark[i].total / BENCH_FRAMES), mark[i].name);
    printf("DONE\n");
    for (;;) tight_loop_contents();
}
