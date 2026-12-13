#include <sys/select.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <strings.h>
#include <arpa/inet.h>
#include <stdio.h>

// Global vars (6 declarations)
int server_fd = 0;
int max_fd = 0;
int next_id = 0;
int client_ids[65535];
char* client_msgs[65535];
fd_set active_set, read_set, write_set;

void printErrorMessage(const char * const msg) {
	if (msg) {
		write(STDERR_FILENO, msg, strlen(msg));
	}
}

// * display fatal error on stderr then exit
int fatal_error() {

	printErrorMessage("Fatal error\n");
	exit(1);
}

void broadcast(int senderFd, char *msg) {
	for (int fd = 0; fd <= max_fd; fd++) {
		if (FD_ISSET(fd, &write_set) && fd != server_fd && fd != senderFd) {
			send(fd, msg, strlen(msg), 0);
		}

	}

}

int extract_message(char **buf, char **msg) {
	char *newbuf;
	int i;

	*msg = NULL;
	if (*buf == NULL) {
		return (0);
	}
	i = 0;
	while ((*buf)[i]) {
		if ((*buf)[i] == '\n') {
			newbuf = calloc(1, (strlen(*buf + i + 1) + 1) * sizeof(char));
			if (!newbuf)
				return (-1);
			strcpy(newbuf, *buf + i + 1);
			*msg = *buf;
			(*msg)[i + 1] = 0;
			*buf = newbuf;
			return (1);
		}
		i++;
	}
	return (0);
}

char *ft_str_join(char *buf, char *add) {
	char *newbuf;
	int len = buf == NULL ? 0 : strlen(buf);
	newbuf = malloc((len + 1 + strlen(add)) * sizeof(char));
	if (!newbuf) {
		return (NULL);
	}
	newbuf[0] = '\0';
	if (buf) {
		strcat(newbuf, buf);
	}
	free(buf);
	strcat(newbuf, add);
	return (newbuf);
}

int main(int argc, char **argv) {

	if (argc != 2) {
		printErrorMessage("This program requires 1 argument");
		return (1);
	}

	int port = atoi(argv[1]);

	server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd < 0) 
		fatal_error();

	struct sockaddr_in  serverAddr;
	bzero(&serverAddr, sizeof(serverAddr));
	serverAddr.sin_family = AF_INET;
	serverAddr.sin_addr.s_addr = htonl(0x7f000001); // for 127.0.0.1
	serverAddr.sin_port = htons(port);

	if (bind(server_fd, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) < 0) {
		close(server_fd);
		fatal_error();
	}

	if (listen(server_fd, 128) < 0) {
		close(server_fd);
		fatal_error();
	}

	max_fd = server_fd;
	FD_ZERO(&active_set);
	FD_SET(server_fd, &active_set);

	char recvBuff[4096];
	char sendBuff[256];

	while (1) {
		read_set = write_set = active_set;
		if (select(max_fd + 1, &read_set, &write_set, NULL, NULL) < 0)
			fatal_error();

		for ( int fd = 0; fd <= max_fd; fd++) {
			if (!FD_ISSET(fd, &read_set))
				continue;
			if (fd == server_fd) {
				int conn_fd = accept(server_fd, NULL, NULL);
				if (conn_fd < 0)
					continue;
				if (conn_fd > max_fd)
					max_fd = conn_fd;
				client_ids[conn_fd] = next_id++;
				client_msgs[conn_fd] = NULL;
				FD_SET(conn_fd, &active_set);
				sprintf(sendBuff, "server: client %d just arrived\n", client_ids[conn_fd]);
				broadcast(conn_fd, sendBuff);
				break ;
			}
			else {
				int bytes = recv(fd, recvBuff, sizeof(recvBuff) - 1, 0);
				if (bytes <= 0) {
					sprintf(sendBuff, "server: client %d just left\n", client_ids[fd]);
					broadcast(fd, sendBuff);
					free(client_msgs[fd]);
					client_msgs[fd] = NULL;
					FD_CLR(fd, &active_set);
					close(fd);
				} else {
					recvBuff[bytes] = '\0';
					client_msgs[fd] = ft_str_join(client_msgs[fd], recvBuff);
					if (!client_msgs[fd]) {
						fatal_error();
					}

					char *msg = NULL;
					int ret;
					while ((ret = extract_message(&client_msgs[fd], &msg)) == 1) {
						sprintf(sendBuff, "client %d: ", client_ids[fd]);
						broadcast(fd, sendBuff);
						broadcast(fd, msg);
						free(msg);
						msg = NULL;
					}
					if (ret == -1)
						fatal_error();
				}
				break ;
			}
		}

	}
	return (0);
}