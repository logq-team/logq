package grep

import (
	"fmt"
	"logq/src/cppengine"
	"logq/src/internal/archive"
	"logq/src/internal/engine"
	"math"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"time"
)

func HandleGrep(req *engine.GrepRequest) (string, error) {
	tempDir, paths, err := archive.UnpackArchive(req.ArchiveName)
	defer func() {
		errIn := os.RemoveAll(tempDir)
		if errIn != nil {
			fmt.Printf("Error in HandleGrep:\ncall os.RemoveAll: %s\n", errIn.Error())
		}
	}()

	if err != nil {
		return "", fmt.Errorf("Error while processing input file: %w", err)
	}

	if len(paths) == 0 {
		return "No log files in archive", nil
	}

	// используем значение от райнтама
	workerThreadNum := runtime.GOMAXPROCS(0)

	var maxMatches uint64 = math.MaxUint64
	if req.MaxMatchesPrepared {
		maxMatches = uint64(req.MaxMatchesFlag)
	}
	start := time.Now()
	res, err := cppengine.GrepCall(paths, req.PatternStrings, cppengine.GrepOptions{
		Workers:    uint32(workerThreadNum),
		CountOnly:  req.CountOnlyFlag,
		MaxMatches: maxMatches,
	})
	seconds := time.Since(start).Seconds()

	if err != nil {
		return "", fmt.Errorf("Error in HandleGrep: %w", err)
	}

	return PrepareGrepOutput(req, tempDir, paths, &res, seconds), nil
}

// TODO можно распараллелить
func PrepareGrepOutput(req *engine.GrepRequest,
	rootDir string,
	paths []string,
	grepResult *cppengine.GrepResult,
	seconds float64) string {
	var output strings.Builder
	var matchingLines uint64
	for statI, fileStats := range grepResult.Files {
		matchingLines += fileStats.MatchingLines
		displayPath, err := filepath.Rel(rootDir, paths[statI])
		if err != nil {
			displayPath = paths[statI]
		}
		output.WriteString(displayPath)

		if fileStats.Status != cppengine.FileOK {
			output.WriteString(": ")
			output.WriteString(statusToString(fileStats.Status))
			output.WriteString("\n\n")
			continue
		}
		output.WriteRune('\n')

		if req.CountOnlyFlag {
			if fileStats.MatchingLines == 1 {
				output.WriteString("1 line matches\n\n")
			} else {
				output.WriteString(
					fmt.Sprintf("%d lines matches\n\n", fileStats.MatchingLines))
			}
		} else {
			for _, currMatch := range fileStats.Matches {
				if req.LineNumFlag {
					output.WriteString(
						fmt.Sprintf("\t%d: %s\n", currMatch.LineNumber, currMatch.Text))
				} else {
					output.WriteString(
						fmt.Sprintf("\t%s\n", currMatch.Text))
				}
			}
			output.WriteRune('\n')
		}

	}

	if grepResult.Truncated {
		output.WriteString("Warning: output limited by --max-matches; remaining matches are not shown\n")
	}
	output.WriteString(fmt.Sprintf("%d files, %d matches, %.1f seconds\n",
		len(grepResult.Files), matchingLines, seconds))

	return output.String()
}

func statusToString(status cppengine.FileStatus) string {
	switch status {
	case cppengine.FileOK:
		return "OK"
	case cppengine.FileOpenError:
		return "OPEN_ERROR"
	case cppengine.FileReadError:
		return "READ_ERROR"
	case cppengine.FileInternalError:
		return "INTERNAL_ERROR"
	default:
		return "UNKNOWN"
	}
}
