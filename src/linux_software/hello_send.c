/*
 * hello_send.c - sends "Hello World" UDP packets from the PC to the Zybo.
 *
 * Usage:   ./hello_send [dest_ip] [num_packets]
 * Default: 192.168.0.139, 5 packets, port 5005, 1 second apart
 *
 * Build (MobaXterm/Cygwin or Linux):  gcc -Wall -o hello_send hello_send.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define DEST_IP_DEFAULT "192.168.0.139"   // Zybo
#define DEST_PORT       25344

int main(int argc, char *argv[])
{
	const char *ip = (argc > 1) ? argv[1] : DEST_IP_DEFAULT;
	int count = (argc > 2) ? atoi(argv[2]) : 5;
	char msg[64];
	struct sockaddr_in dest;
	int i;

	int sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock < 0) { perror("socket"); return 1; }

	memset(&dest, 0, sizeof(dest));
	dest.sin_family = AF_INET;
	dest.sin_port = htons(DEST_PORT);
	if (inet_pton(AF_INET, ip, &dest.sin_addr) != 1)
	{
		fprintf(stderr, "Bad IP address: %s\n", ip);
		return 1;
	}

	printf("Sending %d packets to %s:%d\n", count, ip, DEST_PORT);
	for (i = 0; i < count; i++)
	{
		int len = snprintf(msg, sizeof(msg), "Hello World %d", i);
		if (sendto(sock, msg, len, 0, (struct sockaddr *)&dest, sizeof(dest)) < 0)
		{
			perror("sendto");
			close(sock);
			return 1;
		}
		printf("Sent: %s\n", msg);
		sleep(1);
	}
	close(sock);
	return 0;
}
