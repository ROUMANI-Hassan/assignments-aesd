#include "systemcalls.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static bool execute_command(char *const command[], const char *outputfile)
{
    int output_fd = -1;
    pid_t child_pid;

    if (outputfile != NULL) { // Verify that outputfile is not NULL before attempting to open it
        // 0644 is the permission mode for the file, allowing read and write for the owner, and read-only for group and others
        output_fd = open(outputfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (output_fd == -1) { // fd = -1 indicates an error occurred while opening the file
            return false;
        }
    }

    fflush(NULL);
    child_pid = fork(); // create child process
    if (child_pid == -1) { // check if child process creation failed
        close(output_fd);
        return false;
    }

    if (child_pid == 0) { // child process
        if (output_fd != -1) {
            int res = dup2(output_fd, STDOUT_FILENO);
            if (res == -1) {
                close(output_fd);
                _exit(EXIT_FAILURE);
            }
            close(output_fd);
        }

        execv(command[0], command);

        _exit(EXIT_FAILURE);
    }

    if (output_fd != -1) { // close the output file descriptor in the parent process
        close(output_fd);
    }

    int status;
    while (waitpid(child_pid, &status, 0) == -1) { // wait for the child process to finish
        if (errno != EINTR) { // check if the wait was interrupted by a signal
            return false;
        }
    }

    return status == 0; // return true if the child process exited successfully, false otherwise
}

bool do_system(const char *cmd)
{
    int status;

    if (cmd == NULL) {
        return false;
    }

    status = system(cmd);

    return status != -1;
}

bool do_exec(int count, ...)
{
    if (count < 1) {
        return false;
    }
    va_list args;
    va_start(args, count);
    char * command[count+1];
    int i;
    for(i=0; i<count; i++)
    {
        command[i] = va_arg(args, char *);
    }
    command[count] = NULL;
    va_end(args);
    return execute_command(command, NULL);
}

bool do_exec_redirect(const char *outputfile, int count, ...)
{
    if (outputfile == NULL || count < 1) {
        return false;
    }
    va_list args;
    va_start(args, count);
    char * command[count+1];
    int i;
    for(i=0; i<count; i++)
    {
        command[i] = va_arg(args, char *);
    }
    command[count] = NULL;
    va_end(args);
    return execute_command(command, outputfile);
}
