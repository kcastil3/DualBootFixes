#include <iostream>
#include <string>
#include <unistd.h>
#include <sys/wait.h>
#include <format>

void child_process(int user_input_pipe[], std::string model_path)
{
	close(user_input_pipe[1]);
	dup2(user_input_pipe[0], STDIN_FILENO); // read input from pipe instead of terminal
	close(user_input_pipe[0]);
	execlp("llama", "llama", "cli", "-m", model_path.c_str(), "--simple-io", nullptr);
	perror("execlp");
    _exit(1);
}

int parent_process(pid_t pid, int user_input_pipe[])
{
	close(user_input_pipe[0]);
	std::string user_prompt;
	while (std::getline(std::cin, user_prompt))
	{
		user_prompt += "\n";
		if (write(user_input_pipe[1], user_prompt.c_str(), user_prompt.size()) == -1)
			break;
		if (user_prompt == "/exit\n")
			break;
	}
	close(user_input_pipe[1]);
	waitpid(pid, nullptr, 0);
	return 0;
}

int main(int argc, char* argv[])
{
	int argument_count = 2;
	if (argc != argument_count)
	{
		std::cerr << "Path to local model expected as argument\n";
		return 1;
	}
	std::string model_path = argv[1];
	std::cout << "Running...\n";
	// Create Pipe to communicate between this C++ program and llama cli tool
	int user_input_pipe[2];
	if (pipe(user_input_pipe) == -1)
	{
		perror("Pipe failed");
		return 1;
	}
	
	// Launch dedicated process to run local model
	pid_t pid = fork();
	if (pid == -1)
	{
		perror("Fork failed");
		return 1;
	}

	if (pid == 0)
	{
		child_process(user_input_pipe, model_path);
	}
	return parent_process(pid, user_input_pipe);
}
