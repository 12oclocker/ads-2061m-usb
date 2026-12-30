#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

// owon bitmap dump using owon_dump.c is low resolution
// since we have the detailed capture data in wave.bin
// we can use that capture data to make a hi-res image

// compile
// gcc -O2 -Wall -Wextra owon_plot.c -lm -o owon_plot

// usage
// ./owon_plot wave.bin plot.bmp

#define IMG_W       1200
#define IMG_H       728
#define MARGIN_L    80
#define MARGIN_R    40
#define MARGIN_T    72
#define MARGIN_B    56
#define GRID_W      (IMG_W - MARGIN_L - MARGIN_R)   /* 1080 px (90 px/div across 12 divs) */
#define GRID_H      (IMG_H - MARGIN_T - MARGIN_B)   /* 600 px  (75 px/div across 8 divs)  */

typedef struct {
    int present;
    char name[4];
    int32_t sample_count;
    int32_t timebase_idx;
    int32_t zero_offset;
    int32_t volts_idx;
    int32_t attenuation;
    int bytes_per_sample;
    double volts_per_div;
    double sec_per_div;
    const uint8_t *raw_samples;
} ChannelData;

/* 5x7 uppercase bitmap font (ASCII 32..95) */
static const uint8_t FONT5X7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /* ' ' */ {0x00,0x00,0x5F,0x00,0x00}, /* '!' */
    {0x00,0x07,0x00,0x07,0x00}, /* '"' */ {0x14,0x7F,0x14,0x7F,0x14}, /* '#' */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* '$' */ {0x23,0x13,0x08,0x64,0x62}, /* '%' */
    {0x36,0x49,0x55,0x22,0x50}, /* '&' */ {0x00,0x05,0x03,0x00,0x00}, /* ''' */
    {0x00,0x1C,0x22,0x41,0x00}, /* '(' */ {0x00,0x41,0x22,0x1C,0x00}, /* ')' */
    {0x14,0x08,0x3E,0x08,0x14}, /* '*' */ {0x08,0x08,0x3E,0x08,0x08}, /* '+' */
    {0x00,0x50,0x30,0x00,0x00}, /* ',' */ {0x08,0x08,0x08,0x08,0x08}, /* '-' */
    {0x00,0x60,0x60,0x00,0x00}, /* '.' */ {0x20,0x10,0x08,0x04,0x02}, /* '/' */
    {0x3E,0x51,0x49,0x45,0x3E}, /* '0' */ {0x00,0x42,0x7F,0x40,0x00}, /* '1' */
    {0x42,0x61,0x51,0x49,0x46}, /* '2' */ {0x21,0x41,0x45,0x4B,0x31}, /* '3' */
    {0x18,0x14,0x12,0x7F,0x10}, /* '4' */ {0x27,0x45,0x45,0x45,0x39}, /* '5' */
    {0x3C,0x4A,0x49,0x49,0x30}, /* '6' */ {0x01,0x71,0x09,0x05,0x03}, /* '7' */
    {0x36,0x49,0x49,0x49,0x36}, /* '8' */ {0x06,0x49,0x49,0x29,0x1E}, /* '9' */
    {0x00,0x36,0x36,0x00,0x00}, /* ':' */ {0x00,0x56,0x36,0x00,0x00}, /* ';' */
    {0x08,0x14,0x22,0x41,0x00}, /* '<' */ {0x14,0x14,0x14,0x14,0x14}, /* '=' */
    {0x00,0x41,0x22,0x14,0x08}, /* '>' */ {0x02,0x01,0x51,0x09,0x06}, /* '?' */
    {0x32,0x49,0x79,0x41,0x3E}, /* '@' */ {0x7E,0x11,0x11,0x11,0x7E}, /* 'A' */
    {0x7F,0x49,0x49,0x49,0x36}, /* 'B' */ {0x3E,0x41,0x41,0x41,0x22}, /* 'C' */
    {0x7F,0x41,0x41,0x22,0x1C}, /* 'D' */ {0x7F,0x49,0x49,0x49,0x41}, /* 'E' */
    {0x7F,0x09,0x09,0x09,0x01}, /* 'F' */ {0x3E,0x41,0x49,0x49,0x7A}, /* 'G' */
    {0x7F,0x08,0x08,0x08,0x7F}, /* 'H' */ {0x00,0x41,0x7F,0x41,0x00}, /* 'I' */
    {0x20,0x40,0x41,0x3F,0x01}, /* 'J' */ {0x7F,0x08,0x14,0x22,0x41}, /* 'K' */
    {0x7F,0x40,0x40,0x40,0x40}, /* 'L' */ {0x7F,0x02,0x0C,0x02,0x7F}, /* 'M' */
    {0x7F,0x04,0x08,0x10,0x7F}, /* 'N' */ {0x3E,0x41,0x41,0x41,0x3E}, /* 'O' */
    {0x7F,0x09,0x09,0x09,0x06}, /* 'P' */ {0x3E,0x41,0x51,0x21,0x5E}, /* 'Q' */
    {0x7F,0x09,0x19,0x29,0x46}, /* 'R' */ {0x46,0x49,0x49,0x49,0x31}, /* 'S' */
    {0x01,0x01,0x7F,0x01,0x01}, /* 'T' */ {0x3F,0x40,0x40,0x40,0x3F}, /* 'U' */
    {0x1F,0x20,0x40,0x20,0x1F}, /* 'V' */ {0x3F,0x40,0x38,0x40,0x3F}, /* 'W' */
    {0x63,0x14,0x08,0x14,0x63}, /* 'X' */ {0x07,0x08,0x70,0x08,0x07}, /* 'Y' */
    {0x61,0x51,0x49,0x45,0x43}, /* 'Z' */ {0x00,0x7F,0x41,0x41,0x00}, /* '[' */
    {0x02,0x04,0x08,0x10,0x20}, /* '\' */ {0x00,0x41,0x41,0x7F,0x00}, /* ']' */
    {0x04,0x02,0x01,0x02,0x04}, /* '^' */ {0x40,0x40,0x40,0x40,0x40}  /* '_' */
};

static int32_t read_i32_le(const uint8_t *p) {
    return (int32_t)((uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24));
}

static int16_t read_i16_le(const uint8_t *p) {
    return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void write_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

static void write_u16_le(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

static double lookup_volts_per_div(int32_t idx) {
    static const double table[] = {
        0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 50.0, 100.0
    };
    int count = (int)(sizeof(table) / sizeof(table[0]));
    if(idx >= 0 && idx < count){ return table[idx]; }
    return 1.0;
}

static double lookup_sec_per_div(int32_t idx) {
    static const double table[] = {
        2e-9, 5e-9, 10e-9, 20e-9, 50e-9, 100e-9, 200e-9, 500e-9,
        1e-6, 2e-6, 5e-6, 10e-6, 20e-6, 50e-6, 100e-6, 200e-6, 500e-6,
        1e-3, 2e-3, 5e-3, 10e-3, 20e-3, 50e-3, 100e-3, 200e-3, 500e-3,
        1.0, 2.0, 5.0, 10.0, 20.0, 50.0, 100.0
    };
    int count = (int)(sizeof(table) / sizeof(table[0]));
    if(idx >= 0 && idx < count){ return table[idx]; }
    return 1e-3;
}

/* Search for "CH1" or "CH2" marker starting at search_start */
static size_t find_channel_marker(const uint8_t *buf, size_t file_len, size_t search_start, const char *tag) {
    for(size_t i = search_start; i + 59 <= file_len; i++){
        if(buf[i] == (uint8_t)tag[0] && buf[i + 1] == (uint8_t)tag[1] && buf[i + 2] == (uint8_t)tag[2]){
            return i;
        }
    }
    return 0;
}

static size_t parse_channel_at(const uint8_t *buf, size_t file_len, size_t pos, size_t next_pos, ChannelData *ch) {
    if(pos == 0 || pos + 59 > file_len){ return 0; }

    memset(ch, 0, sizeof(*ch));
    memcpy(ch->name, &buf[pos], 3);
    ch->name[3] = '\0';

    const uint8_t *hdr = &buf[pos + 3];
    int32_t w[14];
    for(int i = 0; i < 14; i++){
        w[i] = read_i32_le(hdr + i * 4);
    }

    int32_t data_bytes   = w[0];
    ch->sample_count     = w[4];
    ch->timebase_idx     = w[6];
    ch->zero_offset      = w[7];
    ch->volts_idx        = w[8];
    ch->attenuation      = (w[9] > 0 && w[9] <= 10000) ? w[9] : 1;

    size_t payload_start = pos + 59;
    size_t avail_bytes   = (next_pos > payload_start) ? (next_pos - payload_start) : (file_len - payload_start);

    if(ch->sample_count <= 0){
        if(data_bytes > 0 && (size_t)data_bytes <= avail_bytes){
            ch->sample_count = data_bytes / 2;
        } else {
            ch->sample_count = (int32_t)(avail_bytes / 2);
        }
    }

    /* Detect 16-bit (2 bytes/sample) vs 8-bit (1 byte/sample) */
    if((size_t)ch->sample_count * 2 <= avail_bytes){
        ch->bytes_per_sample = 2;
    } else if((size_t)ch->sample_count <= avail_bytes){
        ch->bytes_per_sample = 1;
    } else {
        ch->bytes_per_sample = 2;
        ch->sample_count = (int32_t)(avail_bytes / 2);
    }

    if(ch->sample_count <= 1){ return 0; }

    ch->volts_per_div = lookup_volts_per_div(ch->volts_idx) * (double)ch->attenuation;
    ch->sec_per_div   = lookup_sec_per_div(ch->timebase_idx);
    ch->raw_samples   = &buf[payload_start];
    ch->present       = 1;

    printf("%s: %d samples (%d-bit) | %.4g V/div (x%d) | %.4g s/div | zero=%d\n",
           ch->name, ch->sample_count, ch->bytes_per_sample * 8,
           ch->volts_per_div, ch->attenuation, ch->sec_per_div, ch->zero_offset);

    return payload_start + (size_t)ch->sample_count * (size_t)ch->bytes_per_sample;
}

static inline int32_t get_sample(const ChannelData *ch, int32_t idx) {
    if(ch->bytes_per_sample == 2){
        return (int32_t)read_i16_le(ch->raw_samples + (size_t)idx * 2);
    }
    return (int32_t)((int8_t)ch->raw_samples[idx]);
}

static inline void set_px(uint8_t *img, int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    if(x < 0 || x >= IMG_W || y < 0 || y >= IMG_H){ return; }
    size_t idx = ((size_t)y * IMG_W + (size_t)x) * 3;
    img[idx + 0] = r;
    img[idx + 1] = g;
    img[idx + 2] = b;
}

/* Clean Bresenham line clipped to the plot grid */
static void draw_line_clipped(uint8_t *img, int x0, int y0, int x1, int y1,
                              uint8_t r, uint8_t g, uint8_t b) {
    int dx = abs(x1 - x0), sx = (x0 < x1) ? 1 : -1;
    int dy = -abs(y1 - y0), sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while(1){
        if(x0 >= MARGIN_L && x0 <= MARGIN_L + GRID_W &&
           y0 >= MARGIN_T && y0 <= MARGIN_T + GRID_H){
            set_px(img, x0, y0, r, g, b);
            if(y0 + 1 <= MARGIN_T + GRID_H){ set_px(img, x0, y0 + 1, r, g, b); }
        }
        if(x0 == x1 && y0 == y1){ break; }
        int e2 = 2 * err;
        if(e2 >= dy){ err += dy; x0 += sx; }
        if(e2 <= dx){ err += dx; y0 += sy; }
    }
}

static void draw_char(uint8_t *img, int x, int y, char c, int scale, uint8_t r, uint8_t g, uint8_t b) {
    if(c >= 'a' && c <= 'z'){ c = (char)(c - 'a' + 'A'); }
    if(c < 32 || c > 95){ c = '?'; }
    const uint8_t *glyph = FONT5X7[c - 32];

    for(int col = 0; col < 5; col++){
        uint8_t bits = glyph[col];
        for(int row = 0; row < 7; row++){
            if(bits & (1 << row)){
                for(int sy = 0; sy < scale; sy++){
                    for(int sx = 0; sx < scale; sx++){
                        set_px(img, x + col * scale + sx, y + row * scale + sy, r, g, b);
                    }
                }
            }
        }
    }
}

static void draw_text(uint8_t *img, int x, int y, const char *str, int scale, uint8_t r, uint8_t g, uint8_t b) {
    int cx = x;
    while(*str){
        draw_char(img, cx, y, *str, scale, r, g, b);
        cx += 6 * scale;
        str++;
    }
}

static void draw_graticule(uint8_t *img) {
    for(int y = 0; y < IMG_H; y++){
        for(int x = 0; x < IMG_W; x++){
            set_px(img, x, y, 16, 20, 26);
        }
    }

    for(int y = MARGIN_T; y <= MARGIN_T + GRID_H; y++){
        for(int x = MARGIN_L; x <= MARGIN_L + GRID_W; x++){
            set_px(img, x, y, 10, 13, 18);
        }
    }

    for(int d = 1; d < 12; d++){
        int gx = MARGIN_L + (d * GRID_W) / 12;
        uint8_t c = (d == 6) ? 75 : 42;
        for(int y = MARGIN_T; y <= MARGIN_T + GRID_H; y += (d == 6 ? 2 : 4)){
            set_px(img, gx, y, c, c + 5, c + 12);
        }
    }

    for(int d = 1; d < 8; d++){
        int gy = MARGIN_T + (d * GRID_H) / 8;
        uint8_t c = (d == 4) ? 75 : 42;
        for(int x = MARGIN_L; x <= MARGIN_L + GRID_W; x += (d == 4 ? 2 : 4)){
            set_px(img, x, gy, c, c + 5, c + 12);
        }
    }

    int mid_x = MARGIN_L + GRID_W / 2;
    int mid_y = MARGIN_T + GRID_H / 2;
    for(int t = 0; t <= 60; t++){
        int tx = MARGIN_L + (t * GRID_W) / 60;
        for(int dy = -3; dy <= 3; dy++){ set_px(img, tx, mid_y + dy, 85, 92, 105); }
    }
    for(int t = 0; t <= 40; t++){
        int ty = MARGIN_T + (t * GRID_H) / 40;
        for(int dx = -3; dx <= 3; dx++){ set_px(img, mid_x + dx, ty, 85, 92, 105); }
    }

    for(int x = MARGIN_L; x <= MARGIN_L + GRID_W; x++){
        set_px(img, x, MARGIN_T, 110, 120, 135);
        set_px(img, x, MARGIN_T + GRID_H, 110, 120, 135);
    }
    for(int y = MARGIN_T; y <= MARGIN_T + GRID_H; y++){
        set_px(img, MARGIN_L, y, 110, 120, 135);
        set_px(img, MARGIN_L + GRID_W, y, 110, 120, 135);
    }
}

static void plot_channel(uint8_t *img, const ChannelData *ch, uint8_t r, uint8_t g, uint8_t b,
                         double *vmin_out, double *vmax_out) {
    int prev_x = 0, prev_y = 0;
    double vmin = 1e9, vmax = -1e9;
    double px_per_div_y = (double)GRID_H / 8.0; /* 75 px per vertical division */
    int mid_y = MARGIN_T + GRID_H / 2;

    for(int32_t i = 0; i < ch->sample_count; i++){
        int32_t raw = get_sample(ch, i);
        double divs  = (double)(raw - ch->zero_offset) / 25.0;
        double volts = divs * ch->volts_per_div;
        if(volts < vmin){ vmin = volts; }
        if(volts > vmax){ vmax = volts; }

        int x = MARGIN_L + (int)lround(((double)i / (double)(ch->sample_count - 1)) * GRID_W);
        int y = mid_y - (int)lround(divs * px_per_div_y);

        if(i > 0){
            draw_line_clipped(img, prev_x, prev_y, x, y, r, g, b);
        }
        prev_x = x;
        prev_y = y;
    }

    /* Ground reference marker ('1' or '2') on left border */
    int gnd_y = mid_y - (int)lround(((double)ch->zero_offset / 25.0) * px_per_div_y);
    if(gnd_y >= MARGIN_T && gnd_y <= MARGIN_T + GRID_H){
        for(int dy = -6; dy <= 6; dy++){
            for(int dx = -18; dx <= -2; dx++){
                set_px(img, MARGIN_L + dx, gnd_y + dy, r, g, b);
            }
        }
        char tag[2] = { ch->name[2], '\0' };
        draw_text(img, MARGIN_L - 14, gnd_y - 3, tag, 1, 10, 13, 18);
    }

    *vmin_out = vmin;
    *vmax_out = vmax;
}

static int save_bmp24(const char *filename, const uint8_t *img) {
    FILE *fp = fopen(filename, "wb");
    if(!fp){ return 0; }

    uint32_t row_bytes = IMG_W * 3;
    uint32_t pad_bytes = (4 - (row_bytes % 4)) % 4;
    uint32_t stride    = row_bytes + pad_bytes;
    uint32_t img_size  = stride * IMG_H;
    uint32_t file_size = 54 + img_size;

    uint8_t hdr[54] = {0};
    hdr[0] = 'B'; hdr[1] = 'M';
    write_u32_le(&hdr[2], file_size);
    write_u32_le(&hdr[10], 54);
    write_u32_le(&hdr[14], 40);
    write_u32_le(&hdr[18], IMG_W);
    write_u32_le(&hdr[22], IMG_H);
    write_u16_le(&hdr[26], 1);
    write_u16_le(&hdr[28], 24);
    write_u32_le(&hdr[34], img_size);

    fwrite(hdr, 1, 54, fp);

    uint8_t *row_buf = calloc(1, stride);
    if(!row_buf){ fclose(fp); return 0; }

    for(int y = IMG_H - 1; y >= 0; y--){
        const uint8_t *src = img + (size_t)y * IMG_W * 3;
        for(int x = 0; x < IMG_W; x++){
            row_buf[x * 3 + 0] = src[x * 3 + 2]; /* B */
            row_buf[x * 3 + 1] = src[x * 3 + 1]; /* G */
            row_buf[x * 3 + 2] = src[x * 3 + 0]; /* R */
        }
        fwrite(row_buf, 1, stride, fp);
    }

    free(row_buf);
    fclose(fp);
    return 1;
}

int main(int argc, char **argv) {
    const char *in_file  = "wave.bin";
    const char *out_file = "plot.bmp";

    if(argc >= 2){ in_file = argv[1]; }
    if(argc >= 3){ out_file = argv[2]; }

    FILE *fp = fopen(in_file, "rb");
    if(!fp){ perror("fopen input"); return 1; }

    fseek(fp, 0, SEEK_END);
    long fsize = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if(fsize < 70){ fprintf(stderr, "File too small\n"); fclose(fp); return 1; }

    uint8_t *buf = malloc((size_t)fsize);
    if(!buf){ fclose(fp); return 1; }
    if(fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize){ free(buf); fclose(fp); return 1; }
    fclose(fp);

    size_t pos1 = find_channel_marker(buf, (size_t)fsize, 6, "CH1");
    size_t pos2 = find_channel_marker(buf, (size_t)fsize, (pos1 > 0 ? pos1 + 59 : 6), "CH2");

    ChannelData ch1 = {0}, ch2 = {0};
    if(pos1 > 0){ parse_channel_at(buf, (size_t)fsize, pos1, pos2, &ch1); }
    if(pos2 > 0){ parse_channel_at(buf, (size_t)fsize, pos2, (size_t)fsize, &ch2); }

    if(!ch1.present && !ch2.present){
        fprintf(stderr, "No CH1 or CH2 data found in %s\n", in_file);
        free(buf);
        return 1;
    }

    uint8_t *img = malloc((size_t)IMG_W * IMG_H * 3);
    if(!img){ free(buf); return 1; }

    draw_graticule(img);

    char label[128];

    /* CH1 in RED on line 1 (y = 18) */
    if(ch1.present){
        double vmin1 = 0.0, vmax1 = 0.0;
        plot_channel(img, &ch1, 255, 65, 65, &vmin1, &vmax1);
        snprintf(label, sizeof(label), "CH1: %.3gV/DIV (X%d) VPP=%.3gV MIN=%.3gV MAX=%.3gV",
                 ch1.volts_per_div, ch1.attenuation, vmax1 - vmin1, vmin1, vmax1);
        draw_text(img, MARGIN_L, 18, label, 2, 255, 65, 65);
    }

    /* CH2 in YELLOW directly under CH1 on line 2 (y = 42) */
    if(ch2.present){
        double vmin2 = 0.0, vmax2 = 0.0;
        plot_channel(img, &ch2, 255, 225, 45, &vmin2, &vmax2);
        snprintf(label, sizeof(label), "CH2: %.3gV/DIV (X%d) VPP=%.3gV MIN=%.3gV MAX=%.3gV",
                 ch2.volts_per_div, ch2.attenuation, vmax2 - vmin2, vmin2, vmax2);
        draw_text(img, MARGIN_L, 42, label, 2, 255, 225, 45);
    }

    /* Timebase on bottom-left below the grid */
    const ChannelData *ref = ch1.present ? &ch1 : &ch2;
    snprintf(label, sizeof(label), "TIMEBASE: %.3gS/DIV   SAMPLES: %d (%d-BIT)",
             ref->sec_per_div, ref->sample_count, ref->bytes_per_sample * 8);
    draw_text(img, MARGIN_L, IMG_H - 36, label, 2, 200, 210, 220);

    if(!save_bmp24(out_file, img)){
        fprintf(stderr, "Failed to write %s\n", out_file);
        free(img);
        free(buf);
        return 1;
    }

    printf("Rendered %dx%d plot to %s\n", IMG_W, IMG_H, out_file);
    free(img);
    free(buf);
    return 0;
}
