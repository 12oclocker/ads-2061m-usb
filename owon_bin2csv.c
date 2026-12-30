#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

// compile
// gcc -O2 -Wall -Wextra owon_bin2csv.c -o owon_bin2csv

// usage
// ./owon_bin2csv wave.bin wave.csv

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

static int32_t read_i32_le(const uint8_t *p) {
    return (int32_t)((uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24));
}

static int16_t read_i16_le(const uint8_t *p) {
    return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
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

int main(int argc, char **argv) {
    const char *in_file  = "wave.bin";
    const char *out_file = "wave.csv";

    if(argc >= 2){ in_file = argv[1]; }
    if(argc >= 3){ out_file = argv[2]; }

    FILE *fp = fopen(in_file, "rb");
    if(!fp){
        perror("fopen input");
        return 1;
    }

    fseek(fp, 0, SEEK_END);
    long fsize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if(fsize < 70){
        fprintf(stderr, "File too small to be a valid OWON .bin dump\n");
        fclose(fp);
        return 1;
    }

    uint8_t *buf = malloc((size_t)fsize);
    if(!buf){
        fprintf(stderr, "Out of memory\n");
        fclose(fp);
        return 1;
    }

    if(fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize){
        fprintf(stderr, "Failed to read entire file\n");
        free(buf);
        fclose(fp);
        return 1;
    }
    fclose(fp);

    if(memcmp(buf, "SPB", 3) == 0){
        printf("Model header: %.6s\n", buf);
    }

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

    FILE *out = fopen(out_file, "w");
    if(!out){
        perror("fopen output");
        free(buf);
        return 1;
    }

    const ChannelData *ref = ch1.present ? &ch1 : &ch2;
    int32_t total_samples = ref->sample_count;
    if(ch1.present && ch2.present && ch2.sample_count > total_samples){
        total_samples = ch2.sample_count;
    }

    /* PDS6062T screen has 12 horizontal divisions and 25 ADC counts per vertical division */
    double total_time = 12.0 * ref->sec_per_div;
    double dt = total_time / (double)ref->sample_count;

    if(ch1.present && ch2.present){
        fprintf(out, "Time_s,%s_V,%s_V\n", ch1.name, ch2.name);
    } else {
        fprintf(out, "Time_s,%s_V\n", ref->name);
    }

    for(int32_t i = 0; i < total_samples; i++){
        double t = (double)i * dt;

        if(ch1.present && ch2.present){
            double v1 = (i < ch1.sample_count)
                ? (((double)(get_sample(&ch1, i) - ch1.zero_offset) / 25.0) * ch1.volts_per_div)
                : 0.0;
            double v2 = (i < ch2.sample_count)
                ? (((double)(get_sample(&ch2, i) - ch2.zero_offset) / 25.0) * ch2.volts_per_div)
                : 0.0;
            fprintf(out, "%.9e,%.6f,%.6f\n", t, v1, v2);
        } else {
            double v = ((double)(get_sample(ref, i) - ref->zero_offset) / 25.0) * ref->volts_per_div;
            fprintf(out, "%.9e,%.6f\n", t, v);
        }
    }

    fclose(out);
    free(buf);
    printf("Wrote %d rows to %s\n", total_samples, out_file);
    return 0;
}
