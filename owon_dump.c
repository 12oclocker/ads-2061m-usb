#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <libusb-1.0/libusb.h>

// compile
// gcc -O2 -Wall -Wextra owon_dump.c -o owon_dump $(pkg-config --cflags --libs libusb-1.0

// usage
// ./owon_dump START wave.spb
// ./owon_dump STARTBIN wave.bin
// ./owon_dump STARTBMP screen.bmp
// ./owon_dump STARTMEMDEPTH deep.bin

#define OWON_VID        0x5345
#define OWON_PID        0x1234
#define EP_OUT          0x03
#define EP_IN           0x81
#define FIRST_TIMEOUT   5000
#define NEXT_TIMEOUT    300
#define USB_CHUNK_SIZE  4096

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

int main(int argc, char **argv) {
    const char *cmd = "STARTBIN";
    const char *out_file = "wave.bin";

    if(argc >= 2){ cmd = argv[1]; }
    if(argc >= 3){ out_file = argv[2]; }

    libusb_context *ctx = NULL;
    if(libusb_init(&ctx) < 0){
        fprintf(stderr, "Failed to initialize libusb\n");
        return 1;
    }

    libusb_device_handle *dev = libusb_open_device_with_vid_pid(ctx, OWON_VID, OWON_PID);
    if(!dev){
        fprintf(stderr, "Scope (5345:1234) not found.\n");
        libusb_exit(ctx);
        return 1;
    }

    if(libusb_kernel_driver_active(dev, 0) == 1){
        libusb_detach_kernel_driver(dev, 0);
    }

    if(libusb_claim_interface(dev, 0) < 0){
        fprintf(stderr, "Failed to claim USB interface 0\n");
        libusb_close(dev);
        libusb_exit(ctx);
        return 1;
    }

    libusb_clear_halt(dev, EP_IN);

    int transferred = 0;
    int rc = libusb_bulk_transfer(dev, EP_OUT, (unsigned char *)cmd, strlen(cmd), &transferred, FIRST_TIMEOUT);
    if(rc < 0 || transferred != (int)strlen(cmd)){
        fprintf(stderr, "Failed to send command '%s': %s\n", cmd, libusb_error_name(rc));
        libusb_release_interface(dev, 0);
        libusb_close(dev);
        libusb_exit(ctx);
        return 1;
    }

    size_t raw_cap = 2 * 1024 * 1024;
    size_t raw_len = 0;
    uint8_t *raw = malloc(raw_cap);
    if(!raw){
        fprintf(stderr, "Out of memory\n");
        libusb_release_interface(dev, 0);
        libusb_close(dev);
        libusb_exit(ctx);
        return 1;
    }

    uint8_t chunk[USB_CHUNK_SIZE];
    while(1){
        int timeout = (raw_len == 0) ? FIRST_TIMEOUT : NEXT_TIMEOUT;
        int got = 0;
        rc = libusb_bulk_transfer(dev, EP_IN, chunk, sizeof(chunk), &got, timeout);

        if(got > 0){
            if(raw_len + (size_t)got > raw_cap){
                raw_cap *= 2;
                uint8_t *tmp = realloc(raw, raw_cap);
                if(!tmp){
                    fprintf(stderr, "Out of memory\n");
                    free(raw);
                    libusb_release_interface(dev, 0);
                    libusb_close(dev);
                    libusb_exit(ctx);
                    return 1;
                }
                raw = tmp;
            }
            memcpy(raw + raw_len, chunk, (size_t)got);
            raw_len += (size_t)got;
        }

        if(rc == LIBUSB_ERROR_TIMEOUT){
            if(raw_len > 0){ break; }
            fprintf(stderr, "Timeout waiting for scope response\n");
            free(raw);
            libusb_release_interface(dev, 0);
            libusb_close(dev);
            libusb_exit(ctx);
            return 1;
        }
        if(rc < 0){
            fprintf(stderr, "USB read error at %zu bytes: %s\n", raw_len, libusb_error_name(rc));
            free(raw);
            libusb_release_interface(dev, 0);
            libusb_close(dev);
            libusb_exit(ctx);
            return 1;
        }
    }

    FILE *fp = fopen(out_file, "wb");
    if(!fp){
        perror("fopen");
        free(raw);
        libusb_release_interface(dev, 0);
        libusb_close(dev);
        libusb_exit(ctx);
        return 1;
    }

    if(strcmp(cmd, "STARTBMP") == 0){
        /* Skip 12-byte USB header if present; trim trailing USB packet padding via BMP size field */
        size_t offset = (raw_len > 12 && raw[0] != 'B') ? 12 : 0;
        uint32_t bmp_size = (raw_len >= offset + 6) ? read_u32_le(&raw[offset + 2]) : 0;
        if(bmp_size == 0 || offset + bmp_size > raw_len){ bmp_size = (uint32_t)(raw_len - offset); }

        fwrite(raw + offset, 1, bmp_size, fp);
        printf("Saved %u BMP bytes to %s\n", bmp_size, out_file);
    } else {
        /* Strip 12-byte USB frame headers from binary waveform dumps */
        size_t pos = 0;
        size_t saved_bytes = 0;
        int frame_idx = 0;

        while(pos + 12 <= raw_len){
            uint32_t payload_len = read_u32_le(&raw[pos]);
            if(payload_len == 0 || pos + 12 + (size_t)payload_len > raw_len){ break; }

            printf("Frame %d: payload = %u bytes\n", frame_idx + 1, payload_len);
            fwrite(raw + pos + 12, 1, payload_len, fp);
            saved_bytes += payload_len;
            pos += 12 + (size_t)payload_len;
            frame_idx++;
        }

        if(saved_bytes == 0){
            fwrite(raw, 1, raw_len, fp);
            saved_bytes = raw_len;
        }
        printf("Saved %zu bytes across %d frame(s) to %s\n", saved_bytes, frame_idx, out_file);
    }

    fclose(fp);
    free(raw);
    libusb_release_interface(dev, 0);
    libusb_close(dev);
    libusb_exit(ctx);
    return 0;
}
