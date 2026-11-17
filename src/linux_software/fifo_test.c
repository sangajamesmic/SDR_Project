/*
 * radio_fifo_read.c - read 480,000 samples from the radio FIFO and time it
 */

#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <time.h>

// physical addresses
#define RADIO_BASEADDR  0x43C00000
#define FIFO_BASEADDR   0x43C10000

// radio register offsets (32-bit words)
#define ADC_PINC_REG    0x00
#define TUNER_PINC_REG  0x04
#define RADIO_CONTROL   0x08

// FIFO register offsets (bytes)
#define RDFR            0x18
#define RDFO            0x1C
#define RDFD            0x20
#define RLR             0x24

// radio settings
#define CLOCK_HZ        125000000.0
#define TUNER_FREQ      30000000.0
#define ADC_FREQ        30001000.0

// how many samples to read (10 seconds worth)
#define TOTAL_SAMPLES   480000

int main(void)
{
	int fd;
	volatile uint32_t *radio;
	volatile uint32_t *fifo;
	uint32_t adc_pinc;
	uint32_t tuner_pinc;
	uint32_t occupancy;
	uint32_t packet_length;
	uint32_t sample;
	uint32_t total_read = 0;
	struct timespec start_time;
	struct timespec stop_time;
	double elapsed;

	// open physical memory and map the radio and the FIFO
	fd = open("/dev/mem", O_RDWR | O_SYNC);
	radio = (volatile uint32_t *)mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, RADIO_BASEADDR);
	fifo  = (volatile uint32_t *)mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, FIFO_BASEADDR);

	// calculate the 27-bit phase increments
	adc_pinc   = (uint32_t)(ADC_FREQ   * (double)(1U << 27) / CLOCK_HZ);
	tuner_pinc = (uint32_t)(TUNER_FREQ * (double)(1U << 27) / CLOCK_HZ);

	// hold the radio in reset while setting it up
	radio[RADIO_CONTROL / 4] = 1;
	radio[ADC_PINC_REG / 4] = adc_pinc;
	radio[TUNER_PINC_REG / 4] = tuner_pinc;

	printf("Fake ADC PINC: %u\n", adc_pinc);
	printf("Tuner PINC:    %u\n", tuner_pinc);

	// reset the FIFO, then let the radio run
	fifo[RDFR / 4] = 0xA5;
	usleep(1000);
	radio[RADIO_CONTROL / 4] = 0;

	// wait until the FIFO has some data
	while (fifo[RDFO / 4] == 0)
	{
	}

	printf("Hello I am going to read 10 seconds worth of data now...\n");
	fflush(stdout);

	clock_gettime(CLOCK_MONOTONIC, &start_time);

	// read samples one at a time and throw them away
	while (total_read < TOTAL_SAMPLES)
	{
		occupancy = fifo[RDFO / 4];

		while (occupancy > 0 && total_read < TOTAL_SAMPLES)
		{
			packet_length = fifo[RLR / 4];   // must be read before the data
			sample = fifo[RDFD / 4];

			(void)packet_length;
			(void)sample;

			total_read++;
			occupancy--;
		}
	}

	clock_gettime(CLOCK_MONOTONIC, &stop_time);

	elapsed = (stop_time.tv_sec - start_time.tv_sec) +
	          (stop_time.tv_nsec - start_time.tv_nsec) / 1.0e9;

	printf("Finished!\n");
	printf("Total samples read: %u\n", total_read);
	printf("Elapsed time: %.3f seconds\n", elapsed);
	printf("Average sample read rate: %.2f samples/sec\n", total_read / elapsed);

	// stop the radio and clean up
	radio[RADIO_CONTROL / 4] = 1;
	munmap((void *)radio, 4096);
	munmap((void *)fifo, 4096);
	close(fd);

	return 0;
}