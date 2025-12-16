#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
 
/*
 * We will call this norseish, a custom shell program.
 * It's seashell by instructions - but norseish in our hearts.
 * Authors: John Seibert, Jack Norfolk
 *
 * Description:
 * This program implements a simple shell that:
 * 1. Allows users to navigate directories using the "cd" command.
 * 2. Executes simple commands.
 * 3. Supports command piping, input/output redirection, and background jobs.
 * 4. Exits when the user types the "exit" command.
 *
 * Handles a basic bug with the "ash oak elm" test case.
 */
 

/*
* Changes current working directory of a process.
*/ 
void cd(char *path) {
    if (chdir(path) != 0) {
        perror("cd");
    }
}
 
/*
* Handles a bug with the echo "message" | wc test case to produce right length.
* Input: Takes an inputted character buffer and allocates memory for it
* Output: Buffer but without quotes
*/
void remove_quotes(char *str) {
    char *src = str;
    char *dest = str;
    while (*src) 
    {
        if (*src != '"') 
        {
            *dest++ = *src;
        }
        src++;
    }
    *dest = '\0';
}
 
 
int main() {
    char command[256];
    char *args[25];
    char *token;
 
    printf("Welcome to John and Jack's Seashell.\n");
    printf("Type 'exit' to leave the shell.\n");
 
    while (1) {
        printf("SeaShell> "); // I wish this could be norseish. Cooler name tho :(
        fflush(stdout);
 
        if (fgets(command, sizeof(command), stdin) == NULL) {
            break;
        }
 
        command[strcspn(command, "\n")] = '\0';
 
        // I was getting 1 3 14 for wc -c and found why the discrepancy 
        // was going on. I included double quotes.
        remove_quotes(command);
 
        int i = 0;
        token = strtok(command, " ");
        while (token != NULL && i < 24) {
            args[i++] = token;
            token = strtok(NULL, " ");
        }
 
        int background = 0;
        if(i > 0 && strcmp(args[i - 1], "&") == 0) {
            background = 1;
            i--;
        }
        args[i] = NULL;
        if(i == 0) continue;
 
        if (strcmp(args[0], "exit") == 0) {
            printf("Exiting shell.\n");
            break;
        }
 
        // Lines 97-116 suggested by ChatGPT (handles cd ~) we discovered no handling done
        // We check based on lexical differences in "cd" and the typed command and proceed
        if (strcmp(args[0], "cd") == 0) {
            char *targetDir = NULL;
            char expandedPath[999];
            if (args[1] == NULL) {
                fprintf(stderr, "cd: missing argument\n");
            } else if (strcmp(args[1], "~") == 0) {
                targetDir = getenv("HOME");
                if (targetDir == NULL) {
                    fprintf(stderr, "cd: Your HOME environment is not set!\n");
                }
            } else if (args[1][0] == '~') {
                char *home = getenv("HOME");
                if (home == NULL) {
                    fprintf(stderr, "cd: HOME environment variable not set\n");
                } else {
                    snprintf(expandedPath, sizeof(expandedPath), "%s%s", home, args[1] + 1);
                    // Above line redirect the output of printf() function onto a buffer
                    targetDir = expandedPath;
                }
            } else {
                targetDir = args[1];
            }
            if (targetDir != NULL) {
                cd(targetDir);
            }
            continue;
        }
 
        // Multi-pipe handling
        int numCommands = 1;
        for (int j = 0; j < i; j++)
        {
            if (strcmp(args[j], "|") == 0) numCommands++;
        }
 
        if (numCommands > 1)
        {
            char **commands[25];
            int cmdStart = 0;
            int cmdCount = 0;
            for (int j = 0; j <= i; j++) {
                if (j == i || strcmp(args[j], "|") == 0)
                {
                    commands[cmdCount] = &args[cmdStart];
                    args[j] = NULL;
                    cmdStart = j + 1;
                    cmdCount++;
                }
            }
            // lines 113-119 recommended by chatgpt
            int pipefd[2 * (numCommands - 1)];
            for (int j = 0; j < numCommands - 1; j++)
            {
                if (pipe(pipefd + j*2) < 0) {
                    perror("pipe");
                    exit(1);
                }
            }
 
            for (int j = 0; j < numCommands; j++)
            {
                pid_t pid = fork();
                if (pid == 0)
                {
                    if (j > 0)
                    {
                        dup2(pipefd[(j-1)*2], STDIN_FILENO);
                    }
                    if (j < numCommands - 1)
                    {
                        dup2(pipefd[j*2 + 1], STDOUT_FILENO);
                    }
                    for (int k = 0; k < 2*(numCommands - 1); k++)
                        close(pipefd[k]);
 
                    execvp(commands[j][0], commands[j]);
                    perror("execvp");
                    exit(1);
                } else if (pid < 0)
                {
                    perror("fork");
                    exit(1);
                }
            }
            for (int j = 0; j < 2*(numCommands - 1); j++)
            {
                close(pipefd[j]);
            }
            if (!background)
            {
                for (int j = 0; j < numCommands; j++)
                    wait(NULL);
            }
            continue;
        }
 
        pid_t pid = fork();
        if (pid == 0) {
            int inPos = -1, outPos = -1, appendPos = -1;
            for (int j = 0; j < i; j++) {
                if (strcmp(args[j], "<") == 0) inPos = j;
                if (strcmp(args[j], ">") == 0) outPos = j;
                if (strcmp(args[j], ">>") == 0) appendPos = j;
            }
            // Input redirection
            if (inPos != -1 && args[inPos + 1] != NULL)
            {
                FILE *inFile = fopen(args[inPos + 1], "r");
                if (inFile == NULL)
                {
                    perror("fopen");
                    exit(1);
                }
                dup2(fileno(inFile), STDIN_FILENO); //Chatgpt I suggested this method
                fclose(inFile);
                args[inPos] = NULL;
            }
            // Output redirection
            if (outPos != -1 && args[outPos + 1] != NULL)
            {
                FILE *outFile = fopen(args[outPos + 1], "w");
                if (outFile == NULL) {
                    perror("fopen");
                    exit(1);
                }
                dup2(fileno(outFile), STDOUT_FILENO);
                fclose(outFile);
                args[outPos] = NULL;
            }
            // Append redirection
            if (appendPos != -1 && args[appendPos + 1] != NULL)
            {
                FILE *appendFile = fopen(args[appendPos + 1], "a");
                if (appendFile == NULL) {
                    perror("fopen");
                    exit(1);
                }
                dup2(fileno(appendFile), STDOUT_FILENO);
                fclose(appendFile);
                args[appendPos] = NULL;
            }
            execvp(args[0], args);
            perror("execvp");
            exit(1);
        } else if (pid > 0)
        {
            if (!background)
            {
                waitpid(pid, NULL, 0); 
                // method suggested for above line by ChatGPT when bug detected and fixed issue
            }
        } else
        {
            perror("fork");
        }
    }
    return 0;
}
