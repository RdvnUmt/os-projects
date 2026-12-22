#define _GNU_SOURCE // strcasestr için
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

void extractor_process(char *mappedText, size_t start, size_t end,
                       const char *keyword, int pipe_write_fd)
{

  char line[1024];
  int line_pos = 0;

  for (size_t i = start; i < end; i++)
  {
    char current_char = mappedText[i];

    if (current_char == '\n')
    {
      line[line_pos] = '\0';

      if (line_pos > 0 && strcasestr(line, keyword) != NULL)
      {

        line[line_pos] = '\n';
        line[line_pos + 1] = '\0';

        if (write(pipe_write_fd, line, line_pos + 1) == -1)
        {
          perror("Error writing to pipe");
          exit(1);
        }
      }

      line_pos = 0;
    }
    else
    {
      line[line_pos++] = current_char;
    }
  }

  // Dosya newline ile bitmiyorsa diye son satır kontrolü yapıyoruz
  if (line_pos > 0)
  {
    line[line_pos] = '\0';
    if (strcasestr(line, keyword) != NULL)
    {
      line[line_pos] = '\n';
      line[line_pos + 1] = '\0';

      if (write(pipe_write_fd, line, line_pos + 1) == -1)
      {
        perror("Error writing to pipe");
        exit(1);
      }
    }
  }
}

void create_sorter(int pipe_read_fd, int pipe_write_fd, const char *output_file,
                   pid_t *sorter_pid)
{
  pid_t pid = fork();

  if (pid == -1)
  {
    perror("Error forking sorter");
    exit(1);
  }
  else if (pid == 0)
  {
    close(pipe_write_fd);

    if (dup2(pipe_read_fd, STDIN_FILENO) == -1)
    {
      perror("Error redirecting stdin");
      exit(1);
    }
    close(pipe_read_fd);

    int outfd = open(output_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (outfd == -1)
    {
      perror("Error opening output file");
      exit(1);
    }

    if (dup2(outfd, STDOUT_FILENO) == -1)
    {
      perror("Error redirecting stdout");
      exit(1);
    }
    close(outfd);

    char *args[] = {"sort", "-k5", "-n", NULL};
    if (execvp("sort", args) == -1)
    {
      perror("Error executing sort");
      exit(1);
    }
  }
  else
  {
    *sorter_pid = pid;
  }
}

void create_reporter(const char *output_file, pid_t *reporter_pid)
{
  pid_t pid = fork();

  if (pid == -1)
  {
    perror("Error forking reporter");
    exit(1);
  }
  else if (pid == 0)
  {
    int fd = open(output_file, O_RDONLY);

    if (fd == -1)
    {
      perror("Error opening output file");
      exit(1);
    }

    if (dup2(fd, STDIN_FILENO) == -1)
    {
      perror("Error redirecting stdin");
      exit(1);
    }

    close(fd);

    char *args[] = {"wc", "-l", NULL};
    if (execvp("wc", args) == -1)
    {
      perror("Error executing wc");
      exit(1);
    }
  }
  else
  {
    *reporter_pid = pid;
  }
}

// Her satırın başlangıç pozisyonunu bulur
size_t *find_line_positions(char *mappedText, size_t file_size,
                            int *line_count)
{
  // Toplam satır sayısını buluyoruz
  int count = 0;
  for (size_t i = 0; i < file_size; i++)
  {
    if (mappedText[i] == '\n')
    {
      count++;
    }
  }

  // Eğer dosya newline ile bitmiyorsa bir satır daha vardır
  if (mappedText[file_size - 1] != '\n')
  {
    count++;
  }

  *line_count = count;

  // Her satırın başlangıç pozisyonunu kaydediyoruz
  size_t *positions = malloc((count + 1) * sizeof(size_t));
  if (positions == NULL)
  {
    perror("Error allocating line positions");
    exit(1);
  }
  // İlk satır 0'dan başlar
  positions[0] = 0;
  int line_idx = 1;

  for (size_t i = 0; i < file_size; i++)
  {
    if (mappedText[i] == '\n')
    {
      // Satırlar newline'dan sonraki karakter ile  başlar
      if (i + 1 < file_size)
      {
        positions[line_idx++] = i + 1;
      }
    }
  }
  // Son pozisyon dosya sonu
  positions[count] = file_size;

  return positions;
}

int main(int argc, char const *argv[])
{
  if (argc != 5)
  {
    perror("Wrong input format");
    exit(1);
  }

  const char *input_file = argv[1];
  const char *output_file = argv[2];
  int num_workers = atoi(argv[3]);
  const char *keyword = argv[4];

  int fd = open(input_file, O_RDONLY);
  if (fd == -1)
  {
    perror("Error opening input file");
    exit(1);
  }

  struct stat st;
  if (fstat(fd, &st) == -1)
  {
    perror("Error getting file stats");
    exit(1);
  }

  if (st.st_size == 0)
  {
    perror("Input file is empty");
    exit(1);
  }

  char *mappedText = mmap(NULL, st.st_size, PROT_READ, MAP_SHARED, fd, 0);
  if (mappedText == MAP_FAILED)
  {
    perror("Error mapping file to memory");
    exit(1);
  }

  int pipefd[2];
  if (pipe(pipefd) == -1)
  {
    perror("Error creating pipe");
    exit(1);
  }

  pid_t sorter_pid;
  create_sorter(pipefd[0], pipefd[1], output_file, &sorter_pid);

  close(pipefd[0]);

  pid_t *extractor_pids = malloc(num_workers * sizeof(pid_t));

  if (extractor_pids == NULL)
  {
    perror("Error allocating memory for PIDs");
    exit(1);
  }

  int total_lines = 0;
  size_t *line_positions =
      find_line_positions(mappedText, st.st_size, &total_lines);

  int lines_per_worker = total_lines / num_workers;
  int remaining_lines = total_lines % num_workers;

  int current_line = 0;

  for (int i = 0; i < num_workers; i++)
  {
    pid_t pid = fork();
    if (pid == -1)
    {
      perror("Error creating extractor process");
      exit(1);
    }
    else if (pid == 0)
    {
      close(pipefd[0]);

      size_t start_pos = line_positions[current_line];
      int num_lines = lines_per_worker;

      // Kalan satırları ilk extractorlara dağıtıyoruz
      if (i < remaining_lines)
      {
        num_lines++;
      }
      size_t end_pos = line_positions[current_line + num_lines];

      // Extractorlar [start_pos , end_pos) arasındaki satırları işlerler
      // Mesela 11 satır olsa ve 3 extractor olsa
      // 1.extractor [0, 4)
      // 2.extractor [4, 8)
      // 3.extractor [8, 11)

      extractor_process(mappedText, start_pos, end_pos, keyword, pipefd[1]);

      close(pipefd[1]);
      free(line_positions);
      close(fd);
      exit(0);
    }
    else
    {
      extractor_pids[i] = pid;

      current_line += lines_per_worker;
      if (i < remaining_lines)
      {
        current_line++;
      }
    }
  }

  close(pipefd[1]);

  for (int i = 0; i < num_workers; i++)
  {
    if (waitpid(extractor_pids[i], NULL, 0) == -1)
    {
      perror("Error waiting for extractor");
    }
  }

  if (waitpid(sorter_pid, NULL, 0) == -1)
  {
    perror("Error waiting for sorter");
  }

  pid_t reporter_pid;
  create_reporter(output_file, &reporter_pid);
  fflush(stdout);

  if (waitpid(reporter_pid, NULL, 0) == -1)
  {
    perror("Error waiting for sorter");
  }

  close(fd);
  return 0;
}