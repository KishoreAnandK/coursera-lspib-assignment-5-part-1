/*
 * Description: The objective of this C program is to implement a standard UNIX server socket that is capable of handling both IPv4 and IPv6 address types, and DNS resolution.
 * Author: Kishore Anand
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <errno.h>
#include <syslog.h>
#include <fcntl.h>

#include <sys/types.h>
#include <unistd.h>
#include <signal.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>

#define PORT_NUMBER "9000"

#define PRINTF_DEBUG 0

struct addrinfo hints;
struct addrinfo *res = NULL;
struct sockaddr_storage client_addr;

socklen_t client_addrlen;

int sockfd = -1, client_sockfd = -1, status;
char client_ip_string[64];
char client_recv_data[20200];
char recv_data_temp[20200];

FILE *data_file = NULL;

static void signal_handler(int signal_number)
{
	if ((signal_number == SIGINT) || (signal_number == SIGTERM)) {
		#ifdef PRINTF_DEBUG
			printf("Caught signal, exiting...\n");
		#endif
		syslog(LOG_INFO, "Caught signal, exiting");

		/* Close any client connections */
		if (fcntl(client_sockfd, F_GETFL) >= 0)
			close(client_sockfd);

		/* Close the opened output file */
		if (data_file != NULL)
			fclose(data_file);

		/* Also, delete the above file */
		remove("/var/tmp/aesdsocketdata");

		/* Free the Address Info linked list */
		if (res != NULL)
			freeaddrinfo(res);

		/* Close the server's connection (FD) */
		if (fcntl(sockfd, F_GETFL) >= 0)
			close(sockfd);
	}
}

int main(int argc, char **argv)
{
	int fork_ret = 0;
	ssize_t recv_bytes, sent_bytes;

	if ((argc == 2) && (strcmp(argv[1], "-d") == 0))
		fork_ret = fork();

	if (fork_ret == 0) {
		struct sigaction new_action;

		/* Clear all the values for all the variables used */
		memset(&new_action, 0, sizeof(struct sigaction));
		memset(&client_addr, 0, sizeof(struct sockaddr));
		memset(&hints, 0, sizeof(struct addrinfo));
		memset(&client_ip_string, 0, sizeof(client_ip_string));
		memset(&client_recv_data, 0, sizeof(client_recv_data));
		memset(&recv_data_temp, 0, sizeof(recv_data_temp));

		//char *str_token = NULL;
	
		/* Initialize the logging feature, and register the signals */
		openlog(argv[0], 0, LOG_USER);

		new_action.sa_handler = signal_handler;

		if (sigaction(SIGINT, &new_action, NULL) != 0) {
			#ifdef PRINTF_DEBUG
				printf("Error registering for SIGINT: %s\n", strerror(errno));
			#endif
			syslog(LOG_ERR, "Error registering for SIGINT: %s", strerror(errno));

			exit(1);
		}

		if (sigaction(SIGTERM, &new_action, NULL) != 0) {
			#ifdef PRINTF_DEBUG
				printf("Error registering for SIGTERM: %s\n", strerror(errno));
			#endif
			syslog(LOG_ERR, "Error registering for SIGTERM: %s", strerror(errno));

			exit(1);
		}

		/* First, create a TCP socket for the IPv4 domain */
		if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
			#ifdef PRINTF_DEBUG
				printf("socket: %s\n", strerror(errno));
			#endif
			syslog(LOG_ERR, "socket: %s", strerror(errno));
			exit(1);
		}

		/* Next, fill in the required fields of the 'addrinfo' structure, and use them to fetch all the available addresses */
		hints.ai_family = AF_UNSPEC; /* The address family could be either IPv4 or IPv6 */
		hints.ai_socktype = SOCK_STREAM; /* TCP protocol */
		hints.ai_flags = AI_PASSIVE; /* Automatically choose the appropriate IP Addr type constant to bind to all available network interfaces */

		if ((status = getaddrinfo(NULL, PORT_NUMBER, &hints, &res)) != 0) {
			#ifdef PRINTF_DEBUG
				printf("getaddrinfo: %s\n", strerror(errno));
			#endif
			syslog(LOG_ERR, "getaddrinfo: %s", gai_strerror(status));
			exit(1);
		}

		/* Next, use the returned linked-list of 'res' addrinfo structures to 'bind' */
		if (bind(sockfd, res->ai_addr, res->ai_addrlen) == -1) {
			#ifdef PRINTF_DEBUG
				printf("bind: %s\n", strerror(errno));
			#endif
			syslog(LOG_ERR, "bind: %s", strerror(errno));
			exit(1);
		}

		while (1) {
			/* Next, start listening for connection requests from any client using the same port number */
			listen(sockfd, 16);

			/* If any client attempts to connect, then accept the connection */
			client_addrlen = sizeof(struct sockaddr_storage);
			if ((client_sockfd = accept(sockfd, (struct sockaddr *) &client_addr, &client_addrlen)) == -1) {
			#ifdef PRINTF_DEBUG
				printf("accept: %s\n", strerror(errno));
			#endif
				syslog(LOG_ERR, "accept: %s", strerror(errno));
				exit(1);
			}

			/* If the connection is accepted, then find the IP address of the connected client */
			if (client_addr.ss_family == AF_INET) {
				struct sockaddr_in *addr_temp = (struct sockaddr_in *) &client_addr;
				inet_ntop(AF_INET, &addr_temp->sin_addr, client_ip_string, sizeof(client_ip_string));
			} else {
				struct sockaddr_in6 *addr_temp = (struct sockaddr_in6 *) &client_addr;
				inet_ntop(AF_INET6, &addr_temp->sin6_addr, client_ip_string, sizeof(client_ip_string));
			}
	
			#ifdef PRINTF_DEBUG
				printf("Accepted connection from: %s\n", client_ip_string);
			#endif
			syslog(LOG_INFO, "Accepted connection from %s", client_ip_string);

			/* Create a file 'aesdsocketdata' in the path /var/tmp/ which contains all the data sent from the client */
			data_file = fopen("/var/tmp/aesdsocketdata", "a+");

			/* Receive data from the client (until a newline character is found), and write the same into the above file */
			recv_bytes = 1;
			while (recv_bytes > 0) {
				recv_bytes = recv(client_sockfd, client_recv_data, sizeof(client_recv_data), MSG_WAITALL);
		
				#ifdef PRINTF_DEBUG
					printf("Received %ld bytes from client. Data: %s\n", recv_bytes, client_recv_data);
				#endif
				syslog(LOG_DEBUG, "Received %ld bytes from client. Data: %s", recv_bytes, client_recv_data);

				/* Write the data received from the client into the file */
				fwrite(client_recv_data, sizeof(char), recv_bytes, data_file);
				fflush(data_file);

				if ((recv_bytes > 0) && ((client_recv_data[recv_bytes - 1] == '\n')))
					break;
			}

			/* Send the received data back to the client */
			memset(&recv_data_temp, 0, sizeof(recv_data_temp));

			fseek(data_file, 0, SEEK_SET);
			while (fread(recv_data_temp, sizeof(char), sizeof(recv_data_temp), data_file) > 0);

			#ifdef PRINTF_DEBUG
			printf("Data read from the file '/var/tmp/aesdsocketdata': %s\n", recv_data_temp);
			#endif
			syslog(LOG_DEBUG, "Data read from the file '/var/tmp/aesdsocketdata': %s", recv_data_temp);

			if ((sent_bytes = send(client_sockfd, recv_data_temp, strlen(recv_data_temp), 0)) == -1) {
				#ifdef PRINTF_DEBUG
					printf("send: %s\n", strerror(errno));
				#endif
				syslog(LOG_ERR, "send: %s", strerror(errno));
			}

			#ifdef PRINTF_DEBUG
				printf("No. of bytes sent to the client: %ld\n", sent_bytes);
			#endif
			syslog(LOG_DEBUG, "No. of bytes sent to the client: %ld", sent_bytes);

			/* Close the output file */
			fclose(data_file);
			data_file = NULL;

			/* Close the connection to the current client */
			close(client_sockfd);
			#ifdef PRINTF_DEBUG
				printf("Closed connection from: %s\n", client_ip_string);
			#endif
			syslog(LOG_INFO, "Closed connection from %s", client_ip_string);
		}
	}

	return 0;
}

