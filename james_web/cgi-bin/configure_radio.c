/*
 * configure_radio.c - set the radio from the web page form
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

// physical address of the radio
#define RADIO_BASEADDR  0x43C00000

// radio register offsets (bytes)
#define ADC_PINC_REG    0x00
#define TUNER_PINC_REG  0x04
#define RADIO_CONTROL   0x08

#define CLOCK_HZ        125000000.0

int main(void)
{
	char form[256] = {0};
	char *length;
	int adc_freq;
	int tune_freq;
	int streaming;
	int fd;
	volatile uint32_t *radio;

	// every web page reply starts with this line and an empty line
	printf("Content-type: text/html\n\n");
	printf("<h2>Radio Configurator</h2>\n");

	// read the form data sent by the browser
	length = getenv("CONTENT_LENGTH");
	if (length != NULL && atoi(length) > 0 && atoi(length) < 256)
	{
		if (fread(form, 1, atoi(length), stdin) == 0)
		{
			printf("No form data received.<br>\n");
		}
	}

	// the form data looks like: adc_freq_hz=1000&tune_freq_hz=2000&streaming=streaming
	if (sscanf(form, "adc_freq_hz=%d&tune_freq_hz=%d", &adc_freq, &tune_freq) != 2)
	{
		printf("Please enter both frequencies.<br>\n");
		return 0;
	}

	// frequencies must be between 0 and half the clock rate
	if (adc_freq < 0 || adc_freq > CLOCK_HZ / 2 || tune_freq < 0 || tune_freq > CLOCK_HZ / 2)
	{
		printf("Frequencies must be from 0 to 62500000 Hz.<br>\n");
		return 0;
	}

	// "streaming=streaming" is only sent when the box is checked
	streaming = (strstr(form, "streaming=streaming") != NULL);

	// open physical memory and map the radio
	fd = open("/dev/mem", O_RDWR | O_SYNC);
	radio = (volatile uint32_t *)mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, RADIO_BASEADDR);
	if (radio == MAP_FAILED)
	{
		printf("Could not access the radio.<br>\n");
		return 0;
	}

	// calculate the 27-bit phase increments and write them (tuner is negative)
	radio[ADC_PINC_REG / 4]   = (int)(adc_freq * (double)(1 << 27) / CLOCK_HZ);
	radio[TUNER_PINC_REG / 4] = (int)(-tune_freq * (double)(1 << 27) / CLOCK_HZ);

	// control register: 0 = streaming on, 2 = streaming off (bit 1)
	if (streaming)
	{
		radio[RADIO_CONTROL / 4] = 0;
		printf("Streaming is Enabled<br>\n");
	}
	else
	{
		radio[RADIO_CONTROL / 4] = 2;
		printf("Streaming is Disabled<br>\n");
	}

	printf("ADC Freq = %d Hz<br>\n", adc_freq);
	printf("Tune Freq = %d Hz<br>\n", tune_freq);

	return 0;
}
