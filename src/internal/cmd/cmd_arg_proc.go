package cmd

import (
	"errors"
	"os"
)

type Command string

const (
	HelpCommand         Command = "--help"
	GrepCommand         Command = "--grep"
	OverviewCommand     Command = "--overview"
	GrepWithConfCommand Command = "config_grep"
)

const (
	ProgramName = "logq"
)

func ProcessArgs(args []string) (Command, error) {
	// у нас количество аргументов всегда > 1
	if len(args) == 1 {
		return "", errors.New("Type \"" + ProgramName + " --help\" for more information\n")
	}

	commandName := args[1]
	switch commandName {
	case string(HelpCommand):
		return HelpCommand, nil
	case string(GrepCommand):
		//еще минимум 2 аргумента должно быть
		//паттерн и путь к логам
		//we also need minimum 2 args
		//pattern and input path
		if len(args) < 4 {
			return "", errors.New("Not enough arguments\n\"grep\" command usage:\n" +
				ProgramName + " --grep [PATTERN] [INPUT]")
		}

		return GrepCommand, nil
	case string(OverviewCommand):
		//еще минимум 1 аргумент должен быть
		//we also need minimum 1 arg
		if len(args) < 3 {
			return "", errors.New("Not enough arguments\n\"overview\" command usage:\n" +
				ProgramName + " --overview [INPUT]")
		}

		return OverviewCommand, nil
	default:
		//checking whether the operation is a grep command with a config
		if CheckArgsForConfig(args[1:]) {
			return GrepWithConfCommand, nil
		}

		if len(commandName) >= 2 && commandName[:2] == "--" {
			return "", errors.New("Unknown flag\n" +
				"Type \"" + ProgramName + " --help\" for more information\n")
		} else {
			return "", errors.New("Invalid usage\n" +
				"Type \"" + ProgramName + " --help\" for more information\n")
		}

	}
}

func CheckArgsForConfig(args []string) bool {
	if len(args) != 2 {
		return false
	}

	configPath := args[0]
	logsInput := args[1]

	configPathStat, err := os.Stat(configPath)
	if err != nil {
		return false
	}
	logsInputStat, err := os.Stat(logsInput)
	if err != nil {
		return false
	}

	//logsInput can be either archive or directory with log files
	if configPathStat.Mode().IsRegular() && (logsInputStat.IsDir() || logsInputStat.Mode().IsRegular()) {
		return true
	}

	return false
}
