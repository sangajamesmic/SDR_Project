
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <time.h>

// ------------------------------------------------
// Physical addresses
// ------------------------------------------------

#define RADIO_BASEADDR  0x43C00000
#define FIFO_BASEADDR   0x43C10000

// Radio register offsets (32-bit words)
#define ADC_PINC_REG    0x00
#define TUNER_PINC_REG  0x04
#define RADIO_CONTROL   0x08

// AXI4-Stream FIFO register offsets (bytes)
#define RDFR            0x18
#define RDFO            0x1C
#define RDFD            0x20
#define RLR             0x24

// Radio configuration
#define CLOCK_HZ        125000000.0
#define TUNER_FREQ      30000000.0
#define ADC_FREQ        30001000.0

// Test configuration
#define TOTAL_SAMPLES   480000

// ------------------------------------------------
// Map physical address into Linux virtual memory
// ------------------------------------------------

volatile uint32_t *get_pointer(int fd, uint32_t phys_addr)
{
    void *mapped = mmap(
        NULL,
        4096,
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        phys_addr
    );

    if (mapped == MAP_FAILED)
    {
        perror("mmap failed");
        return NULL;
    }

    return (volatile uint32_t *)mapped;
}

// ------------------------------------------------
// Timer helper
// ------------------------------------------------

double elapsed_seconds(struct timespec start,
                       struct timespec stop)
{
    return (stop.tv_sec - start.tv_sec) +
           (stop.tv_nsec - start.tv_nsec) / 1.0e9;
}

// ------------------------------------------------
// Configure radio tuner
// ------------------------------------------------

void configure_radio(volatile uint32_t *radio)
{
    int32_t adc_pinc;
    int32_t tuner_pinc;

    // Calculate 27-bit DDS phase increments
    adc_pinc = (int32_t)(
        ADC_FREQ * (double)(1U << 27) / CLOCK_HZ
    );

    tuner_pinc = (int32_t)(
        TUNER_FREQ * (double)(1U << 27) / CLOCK_HZ
    );

    // Hold DDS in reset
    radio[RADIO_CONTROL / 4] = 1;

    // Configure fake ADC to 30.001 MHz
    radio[ADC_PINC_REG / 4] = (uint32_t)adc_pinc;

    // Configure tuner to -30 MHz
    radio[TUNER_PINC_REG / 4] = (uint32_t)tuner_pinc;

    printf("Radio configuration:\n");
    printf("Fake ADC PINC: %d\n", adc_pinc);
    printf("Tuner PINC:    %d\n", tuner_pinc);

    // Verify register values
    printf("ADC register:   0x%08X\n",
           radio[ADC_PINC_REG / 4]);

    printf("Tuner register: 0x%08X\n",
           radio[TUNER_PINC_REG / 4]);
}

// ------------------------------------------------
// Main
// ------------------------------------------------

int main(void)
{
    int fd;

    volatile uint32_t *radio;
    volatile uint32_t *fifo;

    uint32_t occupancy;
    uint32_t packet_length;
    uint32_t sample;

    uint32_t total_read = 0;

    struct timespec start_time;
    struct timespec stop_time;
    struct timespec wait_start;
    struct timespec current_time;

    double elapsed;

    // --------------------------------------------
    // Open physical memory
    // --------------------------------------------

    fd = open("/dev/mem", O_RDWR | O_SYNC);

    if (fd < 0)
    {
        perror("Unable to open /dev/mem");
        return 1;
    }

    // Map radio peripheral
    radio = get_pointer(fd, RADIO_BASEADDR);

    if (radio == NULL)
    {
        close(fd);
        return 1;
    }

    // Map AXI4-Stream FIFO
    fifo = get_pointer(fd, FIFO_BASEADDR);

    if (fifo == NULL)
    {
        munmap((void *)radio, 4096);
        close(fd);
        return 1;
    }

    // --------------------------------------------
    // Configure radio
    // --------------------------------------------

    printf("\nConfiguring radio for 1 kHz tone...\n");

    configure_radio(radio);

    // --------------------------------------------
    // Reset receive FIFO
    // --------------------------------------------

    // Reset is performed while radio DDS is held
    // in reset, so the stream is inactive.

    fifo[RDFR / 4] = 0xA5;

    usleep(1000);

    // Release radio DDS from reset
    radio[RADIO_CONTROL / 4] = 0;

    printf("Radio started.\n");

    // --------------------------------------------
    // Wait for first received packet
    // --------------------------------------------

    printf("Waiting for FIFO data...\n");

    clock_gettime(CLOCK_MONOTONIC, &wait_start);

    while (fifo[RDFO / 4] == 0)
    {
        clock_gettime(CLOCK_MONOTONIC, &current_time);

        if (elapsed_seconds(wait_start, current_time) > 5.0)
        {
            printf("ERROR: No FIFO data received after 5 seconds.\n");
            goto cleanup;
        }
    }

    // --------------------------------------------
    // Read 480,000 samples
    // --------------------------------------------

    printf("\nHello I am going to read 10 seconds worth of data now...\n");
    fflush(stdout);

    clock_gettime(CLOCK_MONOTONIC, &start_time);

    while (total_read < TOTAL_SAMPLES)
    {
        // Check number of available FIFO words
        occupancy = fifo[RDFO / 4];

        // Process available packets
        while (occupancy > 0 &&
               total_read < TOTAL_SAMPLES)
        {
            // Read packet length (in bytes)
            packet_length = fifo[RLR / 4];

            // TLAST is held HIGH, so every packet
            // should contain exactly one 32-bit word.

            if (packet_length != 4)
            {
                printf("ERROR: Unexpected packet length: %u bytes\n",
                       packet_length);

                goto cleanup;
            }

            // Read and remove one FIFO word
            sample = fifo[RDFD / 4];

            // Discard sample
            (void)sample;

            total_read++;
            occupancy--;
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &stop_time);

    elapsed = elapsed_seconds(start_time, stop_time);

    // --------------------------------------------
    // Print results
    // --------------------------------------------

    printf("Finished!\n");

    printf("Total samples read: %u\n", total_read);

    printf("Elapsed time: %.3f seconds\n", elapsed);

    printf("Average sample read rate: %.2f samples/sec\n",
           total_read / elapsed);

    // --------------------------------------------
    // Cleanup
    // --------------------------------------------

cleanup:

    // Stop radio DDS
    radio[RADIO_CONTROL / 4] = 1;

    munmap((void *)radio, 4096);
    munmap((void *)fifo, 4096);

    close(fd);

    return (total_read == TOTAL_SAMPLES) ? 0 : 1;
}
