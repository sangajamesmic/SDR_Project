/*
 * stream_udp_data.c - send radio FIFO data over UDP
 *
 * Usage: ./stream_udp_data <dest_ip>
 */

#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

// physical address of the FIFO
#define FIFO_BASEADDR   0x43C10000

// FIFO register offsets (bytes)
#define RDFO            0x1C    // how many samples are waiting
#define RDFD            0x20    // sample data
#define RLR             0x24    // length, read before the data

int main(int argc, char *argv[])
{
	uint32_t packet[257];   // 1 counter + 256 samples = 1028 bytes
	struct sockaddr_in dest = {0};
	volatile uint32_t *fifo;
	uint32_t counter = 0;
	int num_samples = 0;
	int sock;
	int fd;

	// check that an ip address was given
	if (argc != 2)
	{
		printf("Usage: %s <dest_ip>\n", argv[0]);
		return 1;
	}

	// set up the destination ip and port
	dest.sin_family = AF_INET;
	dest.sin_port = htons(25344);
	if (inet_pton(AF_INET, argv[1], &dest.sin_addr) != 1)
	{
		printf("Invalid IP address\n");
		return 1;
	}

	sock = socket(AF_INET, SOCK_DGRAM, 0);

	// open physical memory and map the FIFO
	fd = open("/dev/mem", O_RDWR | O_SYNC);
	fifo = (volatile uint32_t *)mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, FIFO_BASEADDR);
	if (fifo == MAP_FAILED)
	{
		printf("Could not access the FIFO (are you root?)\n");
		return 1;
	}

	// run forever
	while (1)
	{
		if (fifo[RDFO / 4] == 0)
		{
			usleep(500);    // FIFO is empty, wait a little
		}
		else
		{
			(void)fifo[RLR / 4];    // must be read before the data
			num_samples++;
			packet[num_samples] = fifo[RDFD / 4];

			// send the packet once it holds 256 samples
			if (num_samples == 256)
			{
				packet[0] = counter;
				sendto(sock, packet, sizeof(packet), 0, (struct sockaddr *)&dest, sizeof(dest));
				counter++;
				num_samples = 0;
			}
		}
	}

	return 0;
}
