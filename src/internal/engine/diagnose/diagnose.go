package diagnose

import (
	"flag"
	"fmt"
	"io"
	"math"
	"os"
	"path/filepath"
	"runtime"
	"slices"
	"strings"
	"time"

	"logq/src/cppengine"
	"logq/src/internal/archive"
)

const usage = "logq --diagnose --config PROFILE.yaml [--workers N] [--timings] ARCHIVE.tar.gz"
const candidateLimit = 128

type evidence struct {
	path string
	cppengine.Match
}

func Run(args []string) (string, error) {
	flags := flag.NewFlagSet("diagnose", flag.ContinueOnError)
	flags.SetOutput(io.Discard)
	config := flags.String("config", "", "diagnostic profile")
	workers := flags.Uint("workers", uint(runtime.GOMAXPROCS(0)), "number of scan workers")
	timings := flags.Bool("timings", false, "show time spent calling the search engine")
	if err := flags.Parse(args); err != nil {
		if err == flag.ErrHelp {
			return usage + "\n", nil
		}
		return "", err
	}
	if *config == "" || flags.NArg() != 1 || *workers == 0 || *workers > math.MaxUint32 {
		return "", fmt.Errorf("usage: %s", usage)
	}

	p, err := loadProfile(*config)
	if err != nil {
		return "", fmt.Errorf("reading profile: %w", err)
	}
	root, paths, err := archive.UnpackArchive(flags.Arg(0))
	if err != nil {
		return "", fmt.Errorf("unpacking archive: %w", err)
	}
	defer os.RemoveAll(root)

	files := make(map[string]string, len(paths))
	for _, path := range paths {
		relative, err := filepath.Rel(root, path)
		if err != nil {
			return "", err
		}
		files[filepath.ToSlash(relative)] = path
	}

	out, scanTime, err := diagnose(p, files, uint32(*workers))
	if err == nil && *timings {
		out += fmt.Sprintf("Search time: %.3f ms (workers requested: %d)\n", float64(scanTime)/float64(time.Millisecond), *workers)
	}
	return out, err
}

func diagnose(p profile, files map[string]string, workers uint32) (string, time.Duration, error) {
	var out strings.Builder
	fmt.Fprintf(&out, "Profile: %s\n", p.Name)
	found := make(map[string]evidence)
	var scanTime time.Duration
	names := make([]string, 0, len(p.Signals))
	for name := range p.Signals {
		names = append(names, name)
	}
	slices.Sort(names)

	for _, name := range names {
		s := p.Signals[name]
		path := p.Sources[s.Source]
		file, ok := files[path]
		if !ok {
			fmt.Fprintf(&out, "Missing source: %s (%s)\n", path, name)
			continue
		}
		start := time.Now()
		match, incomplete, err := findSignal(file, s.ContainsAll, workers)
		scanTime += time.Since(start)
		if err != nil {
			return "", scanTime, fmt.Errorf("signal %s in %s: %w", name, path, err)
		}
		if match.LineNumber > 0 {
			found[name] = evidence{path, match}
		} else if incomplete {
			fmt.Fprintf(&out, "Incomplete scan: %s (%s, candidate limit reached)\n", path, name)
		}
	}

	matched := false
	for _, r := range p.Rules {
		if !hasAllSignals(r.Require, found) {
			continue
		}
		matched = true
		fmt.Fprintf(&out, "\nFinding: %s\nStage: %s\nFailure: %s\n", r.ID, r.Stage, r.Summary)
		for _, signals := range [][]string{r.Require, r.Supporting} {
			for _, name := range signals {
				if e, ok := found[name]; ok {
					fmt.Fprintf(&out, "  %s:%d  %s\n", e.path, e.LineNumber, strings.TrimSuffix(e.Text, "\r"))
				}
			}
		}
	}
	if !matched {
		fmt.Fprintln(&out, "Failure: undetermined")
	}
	fmt.Fprintln(&out, "Patch attribution: undetermined")
	return out.String(), scanTime, nil
}

func hasAllSignals(names []string, found map[string]evidence) bool {
	for _, name := range names {
		if _, ok := found[name]; !ok {
			return false
		}
	}
	return true
}

func findSignal(path string, literals []string, workers uint32) (cppengine.Match, bool, error) {
	// Search for one required literal first to keep the candidate list small
	anchor := literals[0]
	for _, literal := range literals[1:] {
		if len(literal) > len(anchor) {
			anchor = literal
		}
	}
	result, err := cppengine.GrepCall([]string{path}, []string{anchor}, cppengine.GrepOptions{
		Workers:    workers,
		MaxMatches: candidateLimit,
	})
	if err != nil {
		return cppengine.Match{}, false, err
	}
	file := result.Files[0]
	if file.Status != cppengine.FileOK {
		return cppengine.Match{}, false, fmt.Errorf("could not scan source (file status %d)", file.Status)
	}
	for _, match := range file.Matches {
		matches := true
		for _, literal := range literals {
			if !strings.Contains(match.Text, literal) {
				matches = false
				break
			}
		}
		if matches {
			return match, false, nil
		}
	}
	return cppengine.Match{}, result.Truncated, nil
}
