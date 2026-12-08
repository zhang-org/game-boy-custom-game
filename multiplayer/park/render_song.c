// render_song IN.mod OUT.raw: a whole song as 8-bit mono, 24000 samples a second. Made and run by make_assets.py.
#include <stdio.h>
#include <xmp.h>
int main(int argc, char **argv) {
    xmp_context c = xmp_create_context();
    struct xmp_frame_info i;
    if (argc < 3 || xmp_load_module(c, argv[1]) || xmp_start_player(c, 24000, XMP_FORMAT_MONO)) return 1;
    FILE *f = fopen(argv[2], "wb");
    while (xmp_play_frame(c) == 0) {
        xmp_get_frame_info(c, &i);
        if (i.loop_count) break;
        for (int k = 0; k < i.buffer_size / 2; k++) fputc(((short *)i.buffer)[k] >> 8, f);
    }
    return fclose(f);
}
