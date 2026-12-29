// cuts the head out of art/evil_gotham.png and embeds it with the two sounds into src/evil_data.h
//   sh tools/render.sh evil
#import <Cocoa/Cocoa.h>
int main(int argc, char **argv) { @autoreleasepool {
    const int W = 160, H = 230;                         // head crop: x 140..490, y 0..503 of the 616x595 picture
    const double X0 = 140, Y0 = 0, K = W / 350.0;
    static const double P[][2] = {{168,115},{172,45},{205,4},{425,4},{462,45},{470,110},{466,170},{485,172},{486,225},{470,280},{448,292},{432,350},{420,385},{392,445},{352,484},{312,498},{270,484},{228,440},{192,378},{176,292},{155,278},{143,215},{143,172},{165,167}};
#ifdef __APPLE__
    NSImage *im = [[NSImage alloc] initWithContentsOfFile:@"art/evil_gotham.png"];
    CGImageRef cg = [im CGImageForProposedRect:NULL context:nil hints:nil]; if (!cg) return 1;
#else
    CGImageRef cg = cairo_image_surface_create_from_png("art/evil_gotham.png"); if (cairo_surface_status(cg)) return 1;
#endif
    static uint32_t px[160 * 230];
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef g = CGBitmapContextCreate(px, W, H, 8, W * 4, cs, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    CGContextSetInterpolationQuality(g, kCGInterpolationHigh);
    for (int i = 0; i < (int)(sizeof P / sizeof P[0]); i++) { double x = (P[i][0] - X0) * K, y = H - (P[i][1] - Y0) * K; if (!i) CGContextMoveToPoint(g, x, y); else CGContextAddLineToPoint(g, x, y); }
    CGContextClosePath(g); CGContextClip(g);
    CGContextDrawImage(g, CGRectMake(-X0 * K, H - (595 - Y0) * K, 616 * K, 595 * K), cg);
    CGBitmapContextGetData(g);
    FILE *o = fopen(argc > 1 ? argv[1] : "src/evil_data.h", "w"); if (!o) return 1;
    fprintf(o, "/* made by tools/evil_render.m */\n#define EVIL_W %d\n#define EVIL_H %d\nstatic const uint32_t EVIL_PX[%d] = {", W, H, W * H);
    for (int i = 0; i < W * H; i++) fprintf(o, "%s0x%x,", i % 16 ? "" : "\n", px[i]);
    fprintf(o, "\n};\n");
    static const char *snd[2][2] = {{"EVIL_VOICE", "art/evil_voice.wav"}, {"EVIL_LASER", "art/evil_laser.wav"}};
    for (int k = 0; k < 2; k++) {
        FILE *f = fopen(snd[k][1], "rb"); if (!f) return 1;
        fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
        fprintf(o, "static const unsigned char %s[%ld] = {", snd[k][0], n);
        for (long i = 0; i < n; i++) fprintf(o, "%s%d,", i % 32 ? "" : "\n", fgetc(f));
        fprintf(o, "\n};\n"); fclose(f);
    }
    return fclose(o) != 0;
} }
