package config

import (
	"fmt"
	"logq/src/cppengine"
	"logq/src/internal/archive"
	"logq/src/internal/engine/grep"
	"math"
	"runtime"
	"strings"
	"time"
)

type SectionResult struct {
	SectionTitle  string
	SectionParams grep.GrepOptionsForOutput
	Result        *cppengine.GrepResult
}

func HandleConfigGrep(archivePath string, config *GrepConfig) (string, error) {
	input, err := archive.OpenInput(archivePath)
	if err != nil {
		return "", fmt.Errorf("Error while processing input: %w", err)
	}
	defer func() {
		if err := input.Close(); err != nil {
			fmt.Printf("Error in HandleConfigGrep: %s\n", err)
		}
	}()

	paths := input.Files
	if len(paths) == 0 {
		return "No log files in input", nil
	}

	// используем значение от райнтама
	workerThreadNum := runtime.GOMAXPROCS(0)

	sectionResults := make([]SectionResult, 0, len(config.Sections))

	start := time.Now()
	for k, v := range config.Sections {
		var maxMatches uint64 = math.MaxUint64

		//спорный момент
		if v.MaxMatches != 0 {
			maxMatches = uint64(v.MaxMatches)
		}

		res, err := cppengine.GrepCall(paths, v.ContainsAll, cppengine.GrepOptions{
			Workers:    uint32(workerThreadNum),
			CountOnly:  v.CountOnly,
			MaxMatches: maxMatches,
		})

		if err != nil {
			return "", fmt.Errorf("Error in HandleConfigGrep: %w\n", err)
		}

		sectionResults = append(sectionResults, SectionResult{
			k,
			grep.GrepOptionsForOutput{
				v.CountOnly,
				v.ShowLine,
			},
			&res,
		})
	}
	seconds := time.Since(start).Seconds()

	return PrepareConfigGrepOutput(sectionResults, input.Root, input.Files, seconds), nil
}

func PrepareConfigGrepOutput(
	sectionResults []SectionResult,
	rootDir string,
	paths []string,
	seconds float64,
) string {

	var outputRes strings.Builder
	for _, v := range sectionResults {
		output, matchingLines := grep.PrepareGrepOutputWithParams(v.SectionParams, rootDir, paths, v.Result)
		outputRes.WriteString(fmt.Sprintf(
			"Section %s\n", v.SectionTitle,
		))
		outputRes.WriteString(output.String())
		outputRes.WriteString(fmt.Sprintf(
			"Matched lines %d\n", matchingLines))
	}

	outputRes.WriteString(fmt.Sprintf("%.1f seconds\n",
		seconds))

	return outputRes.String()
}
