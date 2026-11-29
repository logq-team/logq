package engine

import (
	"errors"
	"fmt"
	"strconv"
	"strings"
)

/*
--------
	call for checking flags
	for overview op
--------
	important rule: first 2 args from source cmd args slice
	should be thrown away
--------
*/

type OverviewRequest struct {
	ArchiveName string
	AllOption   bool
}

const (
	MaxArgsOverviewAmount = 10
)

const (
	AllFlag = "--all"
)

func PrepareRequestForOverview(args []string) (*OverviewRequest, error) {
	var req OverviewRequest
	req.ArchiveName = args[0]

	if len(args) > MaxArgsOverviewAmount {
		return nil, fmt.Errorf("Too many arguments, you can add at most %d args\n", MaxArgsOverviewAmount)
	}

	for _, s := range args[1:] {
		if err := processOverviewFlag(&req, s); err != nil {
			return nil, err
		}
	}

	return &req, nil
}

func processOverviewFlag(req *OverviewRequest, s string) error {
	switch s {
	case AllFlag:
		if req.AllOption {
			return errors.New("flag \"--all\" passed more than once\n")
		}
		req.AllOption = true
		return nil
	default:
		return fmt.Errorf("Unknown flag: %s\n"+
			"Type \"logq --help\" for more information\n", s)
	}
}

/*
---------
	call for checking flags
	for grep op
---------
	important rule: first 2 args from source cmd args slice
	should be thrown away
---------
example
./build/logq --grep ERROR logs.tar.gz
./build/logq --grep -n ERROR logs.tar.gz
./build/logq --grep -c ERROR logs.tar.gz
./build/logq --grep -n --max-matches 50 ERROR logs.tar.gz
*/

type GrepRequest struct {
	ArchiveNamePrepared bool
	ArchiveName         string
	PatternPrepared     bool
	PatternStrings      []string
	CountOnlyFlag       bool // -c
	LineNumFlag         bool // -n вывод номера строки при выводе
	MaxMatchesPrepared  bool
	MaxMatchesFlag      int // --max-matches остановиться после вывода указанного количества совпавших строк
}

const (
	MaxArgsGrepAmount = 10
)

const (
	PatternArgForMap = "match"
	ArchiveArgForMap = "archive_name"
	CntFlag          = "-c"
	NFlag            = "-n"
	MaxMatchesFlag   = "--max-matches"
)

func PrepareRequestForGrep(args []string) (*GrepRequest, error) {
	var req GrepRequest
	currArgI := 0
	var err error

	if len(args) > MaxArgsGrepAmount {
		return nil, fmt.Errorf("Too many arguments, you can add at most %d args\n", MaxArgsGrepAmount)
	}

	//map for tracking args in slice
	trackingMap := make(map[string]int, 2)

	for currArgI < len(args) {
		currArgI, err = processGrepArg(&req, args, currArgI, trackingMap)
		if err != nil {
			return nil, fmt.Errorf("Error while preparing request for grep: %w", err)
		}
	}

	if !req.PatternPrepared {
		return nil, errors.New("Grep pattern is required")
	}
	if !req.ArchiveNamePrepared {
		return nil, errors.New("Archive name is required")
	}
	if trackingMap[PatternArgForMap] != len(args)-2 || trackingMap[ArchiveArgForMap] != len(args)-1 {
		return nil, errors.New("Pattern and archive name must be last arguments")
	}
	if req.MaxMatchesPrepared && req.MaxMatchesFlag == 0 && !req.CountOnlyFlag {
		return nil, errors.New("Argument for \"--max-matches\" must be positive without -c")
	}

	return &req, nil
}

/*
processing args
it takes args slice, current index in args
processes flag and take argument for flag in source slice
return new index after processing
*/
func processGrepArg(req *GrepRequest, args []string, currI int, trackingMap map[string]int) (int, error) {
	if len(args) <= currI {
		return 0, errors.New("You can't pass index which is more than slice len")
	}

	switch args[currI] {
	case CntFlag:
		if req.CountOnlyFlag {
			return 0, errors.New("flag \"-c\" passed more than once\n")
		}
		req.CountOnlyFlag = true
		return currI + 1, nil
	case NFlag:
		if req.LineNumFlag {
			return 0, errors.New("flag \"-n\" passed more than once\n")
		}
		req.LineNumFlag = true
		return currI + 1, nil
	case MaxMatchesFlag:
		if req.MaxMatchesPrepared {
			return 0, errors.New("flag \"--max-matches\" passed more than once\n")
		}
		req.MaxMatchesPrepared = true
		currI++

		if len(args) <= currI {
			return 0, errors.New("Not enough arguments for \"--max-matches\" flag")
		}

		num, err := strconv.Atoi(args[currI])
		if err != nil {
			return 0, fmt.Errorf("Error while parsing arg: %w", err)
		}
		if num < 0 {
			return 0, errors.New("Argument for \"--max-matches\" can't be negative num")
		}
		req.MaxMatchesFlag = num

		return currI + 1, nil
	default:
		if req.ArchiveNamePrepared {
			return 0, errors.New("Archive name must be last argument")
		}
		if req.PatternPrepared {
			trackingMap[ArchiveArgForMap] = currI
			req.ArchiveNamePrepared = true
			req.ArchiveName = args[currI]
			return currI + 1, nil
		}

		//processing pattern
		keyWordsFromPattern, err := processGrepPattern(args[currI])
		if err != nil {
			return 0, fmt.Errorf("Error while processing pattern: %w", err)
		}
		req.PatternPrepared = true
		req.PatternStrings = keyWordsFromPattern
		trackingMap[PatternArgForMap] = currI

		return currI + 1, nil
	}
}

func processGrepPattern(pattern string) ([]string, error) {
	hasOpeningQuote := len(pattern) > 0 && pattern[0] == '"'
	hasClosingQuote := len(pattern) > 0 && pattern[len(pattern)-1] == '"'
	if hasOpeningQuote != hasClosingQuote || (hasOpeningQuote && len(pattern) == 1) {
		return nil, errors.New("Pattern must have both opening and closing double quotes or don't use quotes")
	}

	quoted := hasOpeningQuote && hasClosingQuote
	if quoted {
		pattern = pattern[1 : len(pattern)-1]
	}

	for _, ch := range pattern {
		isEnglishLetter := ch >= 'A' && ch <= 'Z' || ch >= 'a' && ch <= 'z'
		if !isEnglishLetter && (!quoted || ch != '|') {
			return nil, fmt.Errorf("Pattern contains invalid character: %q", ch)
		}
	}

	if quoted {
		return strings.Split(pattern, "|"), nil
	}
	return []string{pattern}, nil
}
