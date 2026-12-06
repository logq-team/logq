package main

import (
	"fmt"
	"logq/src/internal/cmd"
	"logq/src/internal/engine"
	"logq/src/internal/engine/diagnose"
	"logq/src/internal/engine/grep"
	"logq/src/internal/engine/overview"
	"os"
)

func main() {
	args := os.Args

	commandType, err := cmd.ProcessArgs(args)

	if err != nil {
		fmt.Println(err.Error())
		return
	}

	switch commandType {
	case cmd.HelpCommand:
		fmt.Println(engine.HandleHelp())
	case cmd.DiagnoseCommand:
		output, err := diagnose.Run(args[2:])
		if err != nil {
			fmt.Fprintln(os.Stderr, err)
			os.Exit(1)
		}
		fmt.Print(output)
	case cmd.GrepCommand:
		requestPnt, err := engine.PrepareRequestForGrep(args[2:])
		if err != nil {
			fmt.Println(err.Error())
			break
		}

		output, err := grep.HandleGrep(requestPnt)
		if err != nil {
			fmt.Println(err.Error())
		} else {
			fmt.Println(output)
		}
	case cmd.OverviewCommand:
		requestPnt, err := engine.PrepareRequestForOverview(args[2:])
		if err != nil {
			fmt.Println(err.Error())
			break
		}

		output, err := overview.HandleOverview(requestPnt)
		if err != nil {
			fmt.Println(err.Error())
		} else {
			fmt.Println(output)
		}
	default:
		fmt.Println("Unknown flag")
	}
}
