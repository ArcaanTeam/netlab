#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>

void usage(const char *prog)
{
    printf("Usage: %s [options] <URL>\n", prog);
    printf("Options:\n");
    printf("  -X <method>       Specify request method (GET, POST, etc.)\n");
    printf("  -d <data>         Send POST data\n");
    printf("  -H <header>       Add custom header\n");
    exit(1);
}

int main(int argc, char *argv[])
{
    CURL *curl;
    CURLcode res;
    struct curl_slist *headers = NULL;

    char *method = "GET";
    char *data = NULL;
    char *url = NULL;

    // Parse arguments
    for (int i = 1; i < argc; ++i)
    {
        if (strcmp(argv[i], "-X") == 0 && i + 1 < argc)
        {
            method = argv[++i];
        }
        else if (strcmp(argv[i], "-d") == 0 && i + 1 < argc)
        {
            data = argv[++i];
        }
        else if (strcmp(argv[i], "-H") == 0 && i + 1 < argc)
        {
            headers = curl_slist_append(headers, argv[++i]);
        }
        else if (argv[i][0] == '-')
        {
            usage(argv[0]);
        }
        else
        {
            url = argv[i];
        }
    }

    if (!url)
    {
        usage(argv[0]);
    }

    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl = curl_easy_init();
    if (curl)
    {
        curl_easy_setopt(curl, CURLOPT_URL, url);
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method);
        if (data)
        {
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, data);
        }
        if (headers)
        {
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        }

        // Print response to stdout
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, NULL);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, stdout);

        res = curl_easy_perform(curl);
        if (res != CURLE_OK)
        {
            fprintf(stderr, "Request failed: %s\n", curl_easy_strerror(res));
        }

        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);
    }

    curl_global_cleanup();
    return 0;
}
