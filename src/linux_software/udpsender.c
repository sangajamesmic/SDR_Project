/*
 * udpsender.c - Lab 11 UDP test packet sender (James Sanga)
 *
 * Sends a fixed number of UDP packets in the lab 11 format:
 *   - Destination port 25344
 *   - 1028 data bytes per packet:
 *       bytes 0-3    : 32 bit unsigned frame counter (little endian),
 *                      incremented by one each packet
 *       bytes 4-1027 : 256 complex samples, 16 bit signed I then
 *                      16 bit signed Q (little endian)
 *   - Fake payload: every sample is the pattern 0xDEADBEEF
 *     (I = 0xBEEF, Q = 0xDEAD), so it is easy to spot in Wireshark
 *
 * Usage:   udpsender <dest_ip> <num_packets> [delay_us]
 * Example: ./udpsender 192.168.1.23 10
 *
 * Build:   gcc -O2 -Wall -o udpsender udpsender.c
 */

#define _DEFAULT_SOURCE   // needed for usleep() on some toolchains

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define UDP_DEST_PORT          25344
#define UDP_SAMPLES_PER_PACKET 256
#define UDP_COUNTER_BYTES      4
#define UDP_PAYLOAD_BYTES      (UDP_COUNTER_BYTES + UDP_SAMPLES_PER_PACKET * 4)  // 1028
#define UDP_PATTERN_I          0xBEEF
#define UDP_PATTERN_Q          0xDEAD
#define UDP_DEFAULT_DELAY_US   5242                 // one packet period (256 / 48.8kHz)

// write values byte by byte so the packet is little endian on any CPU
void put_u32_le(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v & 0xFF);
	p[1] = (uint8_t)((v >> 8) & 0xFF);
	p[2] = (uint8_t)((v >> 16) & 0xFF);
	p[3] = (uint8_t)((v >> 24) & 0xFF);
}

void put_u16_le(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v & 0xFF);
	p[1] = (uint8_t)((v >> 8) & 0xFF);
}

// fill buf with one packet: counter followed by 256 I/Q samples,
// every sample is the same 0xDEADBEEF pattern
void build_packet(uint8_t *buf, uint32_t counter)
{
	int i;

	put_u32_le(buf, counter);
	for (i = 0; i < UDP_SAMPLES_PER_PACKET; i++)
	{
		put_u16_le(&buf[UDP_COUNTER_BYTES + i * 4],     UDP_PATTERN_I);
		put_u16_le(&buf[UDP_COUNTER_BYTES + i * 4 + 2], UDP_PATTERN_Q);
	}
}

void print_usage(const char *prog)
{
	fprintf(stderr,
		"Usage: %s <dest_ip> <num_packets> [delay_us]\n"
		"  dest_ip      IPv4 address of the receiver (e.g. 192.168.1.23)\n"
		"  num_packets  number of packets to send\n"
		"  delay_us     optional delay between packets in microseconds (default %d)\n"
		"Example: %s 192.168.1.23 10\n",
		prog, UDP_DEFAULT_DELAY_US, prog);
}

int main(int argc, char *argv[])
{
	char *end = NULL;
	long num_packets;
	long delay_us = UDP_DEFAULT_DELAY_US;
	long n;
	int sock;
	uint8_t buf[UDP_PAYLOAD_BYTES];
	uint32_t counter = 0;
	struct sockaddr_in dest;

	if (argc < 3 || argc > 4)
	{
		print_usage(argv[0]);
		return 1;
	}

	errno = 0;
	num_packets = strtol(argv[2], &end, 10);
	if (errno != 0 || *end != '\0' || num_packets <= 0)
	{
		fprintf(stderr, "Error: num_packets must be a positive integer.\n");
		return 1;
	}

	if (argc == 4)
	{
		errno = 0;
		delay_us = strtol(argv[3], &end, 10);
		if (errno != 0 || *end != '\0' || delay_us < 0)
		{
			fprintf(stderr, "Error: delay_us must be a non-negative integer.\n");
			return 1;
		}
	}

	memset(&dest, 0, sizeof(dest));
	dest.sin_family = AF_INET;
	dest.sin_port = htons(UDP_DEST_PORT);
	if (inet_pton(AF_INET, argv[1], &dest.sin_addr) != 1)
	{
		fprintf(stderr, "Error: '%s' is not a valid IPv4 address.\n", argv[1]);
		return 1;
	}

	sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock < 0)
	{
		perror("socket");
		return 1;
	}

	printf("\r\n\r\n\r\nLab 11 James Sanga - UDP Packet Sender\n\r");
	printf("Sending %ld packets of %d bytes to %s:%d\n\r",
		num_packets, UDP_PAYLOAD_BYTES, argv[1], UDP_DEST_PORT);

	for (n = 0; n < num_packets; n++)
	{
		build_packet(buf, counter);

		if (sendto(sock, buf, UDP_PAYLOAD_BYTES, 0,
			(struct sockaddr *)&dest, sizeof(dest)) != UDP_PAYLOAD_BYTES)
		{
			perror("sendto");
			close(sock);
			return 1;
		}

		counter++;
		if (delay_us > 0 && n + 1 < num_packets)
			usleep((useconds_t)delay_us);
	}

	printf("Done. Sent %u packets.\n\r", (unsigned)counter);
	close(sock);
	return 0;
}
