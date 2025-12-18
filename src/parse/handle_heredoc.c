#include "../include/minishell.h"

volatile sig_atomic_t g_status; // 全局唯一变量

void sigint_heredoc(int sig)
{
    (void)sig;
    g_status = 130;
}

int heredoc_loop(int write_fd, const char *delimiter)
{
    char *line = NULL;
    size_t len;

    signal(SIGINT, sigint_heredoc);
    signal(SIGQUIT, SIG_IGN);

    while (1)
    {
        write(1, "heredoc> ", 9);
        g_status = 0;
        line = get_next_line(STDIN_FILENO); // canonical read

        if (g_status == 130)
        {
            free(line);
            write(1, "\n", 1);
            return -1; // Ctrl+C
        }

        if (!line)
            break; // Ctrl+D

        len = strlen(line);
        if (len > 0 && line[len - 1] == '\n')
            line[len - 1] = '\0';

        if (strcmp(line, delimiter) == 0)
        {
            free(line);
            break;
        }

        write(write_fd, line, strlen(line));
        write(write_fd, "\n", 1);
        free(line);
    }
    return 0;
}

int handle_heredoc(t_redir *redir, t_minishell *shell)
{
    int pipefd[2];
    pid_t pid;
    int status;

    if (pipe(pipefd) < 0)
        return -1;

    pid = fork();
    if (pid < 0)
        return -1;

    if (pid == 0)
    {
        close(pipefd[0]);
        if (heredoc_loop(pipefd[1], redir->filename) < 0)
            exit(130);
        close(pipefd[1]);
        exit(0);
    }

    close(pipefd[1]);
    signal(SIGINT, SIG_IGN);
    signal(SIGQUIT, SIG_IGN);

    waitpid(pid, &status, 0);

    if (WIFEXITED(status))
    {
        shell->last_exit_status = WEXITSTATUS(status);
        if (shell->last_exit_status == 130)
        {
            redir->heredoc_fd = -1;
            return 1;
        }
    }
    else if (WIFSIGNALED(status))
    {
        shell->last_exit_status = 128 + WTERMSIG(status);
        redir->heredoc_fd = -1;
        return 1;
    }

    redir->heredoc_fd = pipefd[0];
    return 0;
}
