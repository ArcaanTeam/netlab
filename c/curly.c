#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <ctype.h>

#define BUFFER_SIZE 4096
#define DEFAULT_HTTP_PORT 80

typedef struct
{
    char *protocol; // http or https (we'll only handle http)
    char *hostname; // www.example.com
    char *path;     // /index.html
    int port;
} URL_INFO;

void print_usage(const char *program_name)
{
    printf("Usage: %s [OPTIONS] URL\n", program_name);
    printf("Options:\n");
    printf("  -v          Verbose mode (show headers)\n");
    printf("  -o FILE     Write output to FILE instead of stdout\n");
    printf("Example:\n");
    printf("  %s http://example.com\n", program_name);
}

URL_INFO *parse_url(const char *url)
{
    URL_INFO *info = malloc(sizeof(URL_INFO));
    if (!info)
        return NULL;

    memset(info, 0, sizeof(URL_INFO));

    // Default values
    info->port = DEFAULT_HTTP_PORT;
    info->path = strdup("/");

    // Parse protocol
    char *protocol_end = strstr(url, "://");
    if (protocol_end)
    {
        info->protocol = strndup(url, protocol_end - url);
        url = protocol_end + 3; // Skip past ://
    }
    else
    {
        info->protocol = strdup("http"); // Default to http
    }

    // Find path (if any)
    char *path_start = strchr(url, '/');
    if (path_start)
    {
        info->path = strdup(path_start);
        info->hostname = strndup(url, path_start - url);
    }
    else
    {
        info->hostname = strdup(url);
    }

    // Check for port in hostname
    char *port_start = strchr(info->hostname, ':');
    if (port_start)
    {
        *port_start = '\0';
        info->port = atoi(port_start + 1);
    }

    return info;
}

void free_url_info(URL_INFO *info)
{
    if (info)
    {
        free(info->protocol);
        free(info->hostname);
        free(info->path);
        free(info);
    }
}

int create_connection(const char *hostname, int port)
{
    struct hostent *host = gethostbyname(hostname);
    if (!host)
    {
        perror("gethostbyname failed");
        return -1;
    }

    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("socket creation failed");
        return -1;
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    memcpy(&server_addr.sin_addr, host->h_addr_list[0], host->h_length);

    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        perror("connection failed");
        close(sockfd);
        return -1;
    }

    return sockfd;
}

void send_http_request(int sockfd, const char *hostname, const char *path)
{
    char request[BUFFER_SIZE];
    snprintf(request, sizeof(request),
             "GET %s HTTP/1.1\r\n"
             "Host: %s\r\n"
             "Connection: close\r\n"
             "User-Agent: simple-curl\r\n"
             "\r\n",
             path, hostname);

    if (send(sockfd, request, strlen(request), 0) < 0)
    {
        perror("send failed");
    }
}

void display_response(int sockfd, int verbose, FILE *output)
{
    char buffer[BUFFER_SIZE];
    ssize_t bytes_received;
    int headers_printed = 0;

    while ((bytes_received = recv(sockfd, buffer, sizeof(buffer) - 1, 0)) > 0)
    {
        buffer[bytes_received] = '\0';

        if (verbose && !headers_printed)
        {
            // Print headers and body
            fputs(buffer, output);
            headers_printed = 1;
        }
        else if (!verbose)
        {
            // Skip headers and only print body
            char *body = strstr(buffer, "\r\n\r\n");
            if (body)
            {
                fputs(body + 4, output); // Skip past \r\n\r\n
                headers_printed = 1;
            }
            else if (headers_printed)
            {
                fputs(buffer, output);
            }
        }
        else
        {
            fputs(buffer, output);
        }
    }

    if (bytes_received < 0)
    {
        perror("recv failed");
    }
}

int main(int argc, char *argv[])
{
    int verbose = 0;
    char *output_file = NULL;
    char *url = NULL;

    // Parse command line arguments
    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "-v") == 0)
        {
            verbose = 1;
        }
        else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc)
        {
            output_file = argv[++i];
        }
        else if (argv[i][0] != '-')
        {
            url = argv[i];
        }
        else
        {
            print_usage(argv[0]);
            return 1;
        }
    }

    if (!url)
    {
        print_usage(argv[0]);
        return 1;
    }

    // Parse URL
    URL_INFO *url_info = parse_url(url);
    if (!url_info)
    {
        fprintf(stderr, "Failed to parse URL\n");
        return 1;
    }

    if (strcmp(url_info->protocol, "http") != 0)
    {
        fprintf(stderr, "Only HTTP protocol is supported\n");
        free_url_info(url_info);
        return 1;
    }

    // Open output file if specified
    FILE *output = stdout;
    if (output_file)
    {
        output = fopen(output_file, "w");
        if (!output)
        {
            perror("Failed to open output file");
            free_url_info(url_info);
            return 1;
        }
    }

    // Create connection
    int sockfd = create_connection(url_info->hostname, url_info->port);
    if (sockfd < 0)
    {
        free_url_info(url_info);
        if (output != stdout)
            fclose(output);
        return 1;
    }

    // Send HTTP request
    send_http_request(sockfd, url_info->hostname, url_info->path);

    // Display response
    display_response(sockfd, verbose, output);

    // Cleanup
    close(sockfd);
    free_url_info(url_info);
    if (output != stdout)
        fclose(output);

    return 0;
}