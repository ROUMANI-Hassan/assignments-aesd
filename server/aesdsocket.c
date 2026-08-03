#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <syslog.h>
#include <unistd.h>

#define PORT 9000
#define DATA_FILE "/var/tmp/aesdsocketdata"

static volatile sig_atomic_t stop_requested = 0;

static void signal_handler(int signal_number)
{
    (void)signal_number;
    stop_requested = 1;
}

static int send_all(int socket_fd, const char *data, size_t length)
{
    size_t sent = 0;

    while (sent < length) {
        ssize_t result = send(socket_fd, data + sent, length - sent, 0);

        if (result == -1) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        sent += (size_t)result;
    }

    return 0;
}

static int append_packet(const char *packet, size_t packet_length)
{
    FILE *file = fopen(DATA_FILE, "a");

    if (file == NULL) {
        syslog(LOG_ERR, "Could not open %s: %s", DATA_FILE, strerror(errno));
        return -1;
    }

    if (fwrite(packet, 1, packet_length, file) != packet_length) {
        syslog(LOG_ERR, "Could not write to %s", DATA_FILE);
        fclose(file);
        return -1;
    }

    if (fclose(file) == EOF) {
        syslog(LOG_ERR, "Could not close %s: %s", DATA_FILE, strerror(errno));
        return -1;
    }

    return 0;
}

static int send_data_file(int client_fd)
{
    char buffer[1024];
    FILE *file = fopen(DATA_FILE, "r");

    if (file == NULL) {
        syslog(LOG_ERR, "Could not open %s: %s", DATA_FILE, strerror(errno));
        return -1;
    }

    while (!feof(file)) {
        size_t bytes_read = fread(buffer, 1, sizeof(buffer), file);

        if (bytes_read > 0 && send_all(client_fd, buffer, bytes_read) == -1) {
            syslog(LOG_ERR, "Could not send data: %s", strerror(errno));
            fclose(file);
            return -1;
        }
        if (ferror(file)) {
            syslog(LOG_ERR, "Could not read %s", DATA_FILE);
            fclose(file);
            return -1;
        }
    }

    fclose(file);
    return 0;
}

static int handle_client(int client_fd)
{
    char received[1024];
    char *packet = NULL;
    size_t packet_size = 0;
    int result = 0;

    while (!stop_requested) {
        ssize_t bytes_received = recv(client_fd, received, sizeof(received), 0);

        if (bytes_received == 0) {
            break;
        }
        if (bytes_received == -1) {
            if (errno == EINTR) {
                continue;
            }
            syslog(LOG_ERR, "Receive failed: %s", strerror(errno));
            result = -1;
            break;
        }

        char *larger_packet = realloc(packet, packet_size +
                                      (size_t)bytes_received);
        if (larger_packet == NULL) {
            syslog(LOG_ERR, "Memory allocation failed");
            result = -1;
            break;
        }

        packet = larger_packet;
        memcpy(packet + packet_size, received, (size_t)bytes_received);
        packet_size += (size_t)bytes_received;

        for (;;) {
            char *newline = memchr(packet, '\n', packet_size);
            size_t complete_size;

            if (newline == NULL) {
                break;
            }

            complete_size = (size_t)(newline - packet) + 1;
            if (append_packet(packet, complete_size) == -1 ||
                send_data_file(client_fd) == -1) {
                result = -1;
                break;
            }

            packet_size -= complete_size;
            memmove(packet, packet + complete_size, packet_size);
        }

        if (result == -1) {
            break;
        }
    }

    free(packet);
    return result;
}

int main(int argc, char *argv[])
{
    bool daemon_mode = false;
    struct sockaddr_in server_address;
    struct sigaction action;
    int server_fd;
    int reuse = 1;

    openlog("aesdsocket", LOG_PID, LOG_USER);

    if (argc == 2 && strcmp(argv[1], "-d") == 0) {
        daemon_mode = true;
    } else if (argc != 1) {
        syslog(LOG_ERR, "Usage: %s [-d]", argv[0]);
        return -1;
    }

    memset(&action, 0, sizeof(action));
    action.sa_handler = signal_handler;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGTERM, &action, NULL) == -1) {
        syslog(LOG_ERR, "Could not install signal handlers: %s",
               strerror(errno));
        return -1;
    }
    signal(SIGPIPE, SIG_IGN);

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        syslog(LOG_ERR, "Socket creation failed: %s", strerror(errno));
        return -1;
    }

    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = htonl(INADDR_ANY);
    server_address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&server_address,
             sizeof(server_address)) == -1) {
        syslog(LOG_ERR, "Bind failed: %s", strerror(errno));
        close(server_fd);
        return -1;
    }

    if (daemon_mode) {
        pid_t child_pid = fork();

        if (child_pid == -1) {
            syslog(LOG_ERR, "Fork failed: %s", strerror(errno));
            close(server_fd);
            return -1;
        }
        if (child_pid > 0) {
            close(server_fd);
            return 0;
        }
        if (setsid() == -1) {
            syslog(LOG_ERR, "setsid failed: %s", strerror(errno));
            close(server_fd);
            return -1;
        }
    }

    if (listen(server_fd, 10) == -1) {
        syslog(LOG_ERR, "Listen failed: %s", strerror(errno));
        close(server_fd);
        return -1;
    }

    while (!stop_requested) {
        struct sockaddr_in client_address;
        socklen_t address_length = sizeof(client_address);
        char client_ip[INET_ADDRSTRLEN] = "unknown";
        int client_fd = accept(server_fd, (struct sockaddr *)&client_address,
                               &address_length);

        if (client_fd == -1) {
            if (errno == EINTR) {
                continue;
            }
            syslog(LOG_ERR, "Accept failed: %s", strerror(errno));
            close(server_fd);
            return -1;
        }

        inet_ntop(AF_INET, &client_address.sin_addr, client_ip,
                  sizeof(client_ip));
        syslog(LOG_DEBUG, "Accepted connection from %s", client_ip);

        handle_client(client_fd);
        close(client_fd);

        syslog(LOG_DEBUG, "Closed connection from %s", client_ip);
    }

    syslog(LOG_DEBUG, "Caught signal, exiting");
    close(server_fd);
    unlink(DATA_FILE);
    closelog();
    return 0;
}
