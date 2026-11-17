/*
 * hello_recv.c - run on the Zybo to confirm the packets arrive.
 * Listens on UDP port 5005 and prints whatever it receives.
 *
 * Build:  gcc -Wall -o hello_recv hello_recv.c
 * Run:    ./hello_recv      (Ctrl+C to stop)
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define LISTEN_PORT 25344

int main()
{
	char buf[1500];
	struct sockaddr_in me, from;
	socklen_t fromlen = sizeof(from);

	int sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock < 0) { perror("socket"); return 1; }

	memset(&me, 0, sizeof(me));
	me.sin_family = AF_INET;
	me.sin_addr.s_addr = htonl(INADDR_ANY);
	me.sin_port = htons(LISTEN_PORT);
	if (bind(sock, (struct sockaddr *)&me, sizeof(me)) < 0)
	{
		perror("bind");
		return 1;
	}

	printf("Listening on UDP port %d...\n", LISTEN_PORT);
	fflush(stdout);
	while (1)
	{
		ssize_t n = recvfrom(sock, buf, sizeof(buf) - 1, 0,
		                     (struct sockaddr *)&from, &fromlen);
		if (n < 0) { perror("recvfrom"); break; }
		buf[n] = '\0';
		printf("Received %zd bytes from %s: %s\n", n, inet_ntoa(from.sin_addr), buf);
		fflush(stdout);
	}
	close(sock);
	return 0;
}
