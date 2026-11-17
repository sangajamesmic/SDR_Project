/*
 * udpsender.c - Lab 11 UDP test packet sender (James Sanga)
 *
 * Sends UDP packets to port 25344. Each packet is 1028 bytes:
 *   bytes 0-3    : frame counter (little endian), goes up by 1 each packet
 *   bytes 4-1027 : 256 samples, each sample is I then Q (16 bits each, little endian)
 * Every sample is 0xDEADBEEF.
 *
 * Usage:   ./udpsender <dest_ip> <num_packets>
 * Example: ./udpsender 192.168.1.23 10
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

int main(int argc, char *argv[])
{
	unsigned char buf[1028];
	struct sockaddr_in dest;
	int sock;
	int num_packets;
	int n;
	int i;
	unsigned int counter = 0;

	num_packets = atoi(argv[2]);

	// set up the destination ip and port
	memset(&dest, 0, sizeof(dest));
	dest.sin_family = AF_INET;
	dest.sin_port = htons(25344);
	inet_pton(AF_INET, argv[1], &dest.sin_addr);

	sock = socket(AF_INET, SOCK_DGRAM, 0);

	for (n = 0; n < num_packets; n++)
	{
		// frame counter, lowest byte first
		buf[0] = counter & 0xFF;
		buf[1] = (counter >> 8) & 0xFF;
		buf[2] = (counter >> 16) & 0xFF;
		buf[3] = (counter >> 24) & 0xFF;

		// 256 samples, each one is EF BE AD DE on the wire
		for (i = 0; i < 256; i++)
		{
			buf[4 + i * 4]     = 0xEF;   // I low byte
			buf[4 + i * 4 + 1] = 0xBE;   // I high byte
			buf[4 + i * 4 + 2] = 0xAD;   // Q low byte
			buf[4 + i * 4 + 3] = 0xDE;   // Q high byte
		}

		sendto(sock, buf, 1028, 0, (struct sockaddr *)&dest, sizeof(dest));

		counter++;
		usleep(5242);   // small pause between packets
	}

	printf("Sent %d packets\n", num_packets);
	close(sock);
	return 0;
}