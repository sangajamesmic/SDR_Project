#define _DEFAULT_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define RADIO_TUNER_FAKE_ADC_PINC_OFFSET 0
#define RADIO_TUNER_TUNER_PINC_OFFSET 1
#define RADIO_TUNER_CONTROL_REG_OFFSET 2
#define RADIO_PERIPH_ADDRESS 0x43c00000
#define RADIO_TUNER_TIMER_CLOCK_HZ 125000000.0  // system clock (125MHz)
#define MAX_FREQ_HZ 62500000                    // half of the system clock

// Use /dev/mem to get a pointer to the peripheral. Returns NULL on failure.
static volatile unsigned int *get_a_pointer(unsigned int phys_addr)
{
    int mem_fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (mem_fd < 0)
        return NULL;

    void *map_base = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, mem_fd, phys_addr);
    close(mem_fd);  // the mapping stays valid after closing
    if (map_base == MAP_FAILED)
        return NULL;

    return (volatile unsigned int *)map_base;
}

static void radioTuner_tuneRadio(volatile unsigned int *ptrToRadio, double tune_frequency)
{
    double pinc = -tune_frequency * (double)(1 << 27) / RADIO_TUNER_TIMER_CLOCK_HZ;
    *(ptrToRadio + RADIO_TUNER_TUNER_PINC_OFFSET) = (int)pinc;
}

static void radioTuner_setAdcFreq(volatile unsigned int *ptrToRadio, double freq)
{
    double pinc = freq * (double)(1 << 27) / RADIO_TUNER_TIMER_CLOCK_HZ;
    *(ptrToRadio + RADIO_TUNER_FAKE_ADC_PINC_OFFSET) = (int)pinc;
}

// Copy the value of one form field into out. Returns 1 if the field was found.
static int get_value(const char *body, const char *name, char *out, size_t out_size)
{
    size_t name_len = strlen(name);
    const char *p = body;

    while (*p)
    {
        size_t pair_len = strcspn(p, "&");  // length of one "name=value" pair
        if (pair_len > name_len && strncmp(p, name, name_len) == 0 && p[name_len] == '=')
        {
            snprintf(out, out_size, "%.*s", (int)(pair_len - name_len - 1), p + name_len + 1);
            return 1;
        }
        p += pair_len;
        if (*p == '&')
            p++;
    }
    return 0;
}

// Read a form field as an integer. Returns 1 on success.
static int get_int(const char *body, const char *name, int *result)
{
    char text[32];
    char *end;
    long value;

    if (!get_value(body, name, text, sizeof(text)))
        return 0;

    errno = 0;
    value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || errno != 0 || value < INT_MIN || value > INT_MAX)
        return 0;

    *result = (int)value;
    return 1;
}

int main(void)
{
    char body[256] = {0};
    char streaming[16] = {0};
    int adc_freq_hz = 0;
    int tune_freq_hz = 0;

    // Read the data sent by the form (POST)
    const char *len_str = getenv("CONTENT_LENGTH");
    long len = len_str ? strtol(len_str, NULL, 10) : 0;
    if (len > 0 && len < (long)sizeof(body))
    {
        size_t got = fread(body, 1, (size_t)len, stdin);
        body[got] = '\0';
    }

    // Send the result to the browser
    printf("Content-type: text/html\r\n\r\n");
    printf("<html>\n");
    printf("<head>\n");
    printf("<title>Radio Configurator</title>\n");
    printf("</head>\n");
    printf("<body>\n");
    printf("<h2>Radio Configurator</h2>\n");

    if (!get_int(body, "adc_freq_hz", &adc_freq_hz) ||
        !get_int(body, "tune_freq_hz", &tune_freq_hz))
    {
        printf("Please enter a whole number for both frequencies.<br>\n");
    }
    else if (adc_freq_hz < 0 || adc_freq_hz > MAX_FREQ_HZ ||
             tune_freq_hz < 0 || tune_freq_hz > MAX_FREQ_HZ)
    {
        printf("Frequencies must be from 0 to %d Hz.<br>\n", MAX_FREQ_HZ);
    }
    else
    {
        volatile unsigned int *my_periph = get_a_pointer(RADIO_PERIPH_ADDRESS);

        if (my_periph == NULL)
        {
            printf("Could not access the radio through /dev/mem.<br>\n");
        }
        else
        {
            printf("Setting up the radio now...<br>\n");
            *(my_periph + RADIO_TUNER_CONTROL_REG_OFFSET) = 0; // make sure radio isn't in reset
            radioTuner_setAdcFreq(my_periph, adc_freq_hz);
            radioTuner_tuneRadio(my_periph, tune_freq_hz);
            printf("ADC Freq = %d, Tune Freq = %d<br>\n", adc_freq_hz, tune_freq_hz);

            // the checkbox field is only sent when the box is checked
            if (get_value(body, "streaming", streaming, sizeof(streaming)) &&
                strcmp(streaming, "streaming") == 0)
                printf("streaming is Enabled<br>\n");
            else
                printf("streaming is Disabled<br>\n");
        }
    }

    printf("</body>\n");
    printf("</html>\n");
    return 0;
}
