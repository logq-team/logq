package cppengine

/*
#include "lq_grep.h"
#include <stdlib.h>
*/
import "C"
import (
	"errors"
	"runtime"
	"strings"
	"unsafe"
)

// GrepOptions controls engine execution and collection of matching lines
type GrepOptions struct {
	// Requested number of C++ workers with a minimum of 1
	Workers uint32
	// Count all matching lines without collecting their text
	CountOnly bool
	// Global limit on returned lines across all files
	// Must be positive unless CountOnly is true where this limit is ignored
	MaxMatches uint64
}

// GrepResult owns Go copies which remain valid after releasing the native result
type GrepResult struct {
	// Complete per-file counts, statuses and matches in the same order as input paths
	Files []GrepFileStats
	// True only when MaxMatches caused matching lines to be omitted
	// File counts remain complete and CountOnly always returns false here
	Truncated bool
}

// GrepFileStats corresponds to the input path at the same index
type GrepFileStats struct {
	// Total physical lines including a final nonempty line without LF
	Lines uint64
	// Lines matching at least one pattern counted once per line
	MatchingLines uint64
	// File processing status with zero counts and no matches on failure
	Status FileStatus
	// Matching lines ordered by line number
	// Empty in CountOnly mode and otherwise limited by the global MaxMatches
	Matches []Match
}

// Match contains a one based line number
// Text excludes the final LF and preserves other bytes including CR
type Match struct {
	// One based physical line number in the source file
	LineNumber uint64
	// Original line without its final LF preserving CR and embedded NUL
	// This Go string remains valid after the native result is freed
	Text string
}

func GrepCall(paths []string, patterns []string, options GrepOptions) (GrepResult, error) {
	if len(patterns) == 0 {
		return GrepResult{}, errors.New("At least one pattern is required")
	}
	for _, path := range paths {
		if strings.IndexByte(path, 0) >= 0 {
			return GrepResult{}, errors.New("File path must not contain NUL")
		}
	}

	cPaths := make([]*C.char, len(paths))
	for i, p := range paths {
		cPaths[i] = C.CString(p)
	}
	defer func() {
		for _, p := range cPaths {
			C.free(unsafe.Pointer(p))
		}
	}()

	cPatterns := make([]C.lq_pattern, len(patterns))
	for i, p := range patterns {
		cPatterns[i] = C.lq_pattern{
			data:   C.CString(p),
			length: C.size_t(len(p)),
		}
	}
	defer func() {
		for _, p := range cPatterns {
			C.free(unsafe.Pointer(p.data))
		}
	}()

	countOnly := C.int32_t(0)
	if options.CountOnly {
		countOnly = 1
	}

	var pathData **C.char
	if len(cPaths) > 0 {
		pathData = &cPaths[0]
	}
	req := &C.lq_grep_request{
		paths:         pathData,
		file_count:    C.size_t(len(paths)),
		patterns:      &cPatterns[0],
		pattern_count: C.size_t(len(patterns)),
		workers:       C.uint32_t(options.Workers),
		max_matches:   C.uint64_t(options.MaxMatches),
		count_only:    countOnly,
	}

	var pinner runtime.Pinner
	defer pinner.Unpin()

	res := &C.lq_grep_result{}
	pinner.Pin(res)
	defer C.lq_grep_free(res)

	pinner.Pin(req)
	if len(cPaths) > 0 {
		pinner.Pin(&cPaths[0])
	}
	pinner.Pin(&cPatterns[0])

	status := C.lq_grep(req, res)
	if status != C.LQ_CALL_OK {
		var outErr error
		switch status {
		case C.LQ_CALL_INVALID_ARGUMENT:
			outErr = errors.New("Processing failed: invalid argument")
		case C.LQ_CALL_UNSUPPORTED:
			outErr = errors.New("Processing failed: unsupported")
		case C.LQ_CALL_INTERNAL_ERROR:
			outErr = errors.New("Processing failed: internal error")
		default:
			outErr = errors.New("Processing failed: unknown engine status")
		}
		return GrepResult{}, outErr
	}

	out := GrepResult{
		Files:     make([]GrepFileStats, int(res.file_count)),
		Truncated: res.truncated != 0,
	}

	if res.file_count > 0 {
		files := unsafe.Slice(res.files, res.file_count)
		for i, r := range files {
			out.Files[i] = GrepFileStats{
				Lines:         uint64(r.lines),
				MatchingLines: uint64(r.matching_lines),
				Status:        FileStatus(r.status),
			}
		}
	}

	if res.match_count > 0 {
		matches := unsafe.Slice(res.matches, res.match_count)
		for _, r := range matches {
			fileIndex := int(r.file_index)
			out.Files[fileIndex].Matches = append(out.Files[fileIndex].Matches, Match{
				LineNumber: uint64(r.line_number),
				Text:       string(unsafe.Slice((*byte)(unsafe.Pointer(r.text)), r.length)),
			})
		}
	}

	return out, nil
}
