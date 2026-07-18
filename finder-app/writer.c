#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <syslog.h>

int main(int argc, char *argv[])
{
    openlog("writer", LOG_PID, LOG_USER);

    if (argc != 3) {
        syslog(LOG_ERR, "Expected two arguments: writefile and writestr");
        fprintf(stderr, "Usage: %s <writefile> <writestr>\n", argv[0]);
        closelog();
        return 1;
    }

    syslog(LOG_DEBUG, "Writing %s to %s", argv[2], argv[1]);

    char *filename = argv[1];
    FILE *file = fopen(filename, "w");
    if (file == NULL) {
        syslog(LOG_ERR, "Failed to open %s for writing: %s", filename,
               strerror(errno));
        closelog();
        return 1;
    }

    size_t len = strlen(argv[2]);
    size_t written = fwrite(argv[2], sizeof(char), len, file);
    if (written != len) {
        syslog(LOG_ERR, "Failed to write to %s: %s", filename,
               strerror(errno));
        fclose(file);
        closelog();
        return 1;
    }

    if (fclose(file) == EOF) {
        syslog(LOG_ERR, "Failed to close %s: %s", filename, strerror(errno));
        closelog();
        return 1;
    }

    closelog();
    return 0;
}
