package cppengine

import (
	"os"
	"path/filepath"
	"reflect"
	"testing"
)

func writeGrepLog(t *testing.T, dir, name, text string) string {
	t.Helper()
	path := filepath.Join(dir, name)
	if err := os.WriteFile(path, []byte(text), 0600); err != nil {
		t.Fatal(err)
	}
	return path
}

func TestGrepCallGlobalLimitAndCountOnly(t *testing.T) {
	dir := t.TempDir()
	first := writeGrepLog(t, dir, "api.log", "INFO\nERROR timeout\r\nERROR again\n")
	second := writeGrepLog(t, dir, "worker.log", "timeout retry\nINFO\n")
	paths := []string{first, first + ".missing", second}
	for _, workers := range []uint32{1, 4} {
		for _, countOnly := range []bool{false, true} {
			result, err := GrepCall(paths, []string{"ERROR", "timeout"}, GrepOptions{
				Workers: workers, CountOnly: countOnly, MaxMatches: 2,
			})
			if err != nil {
				t.Fatal(err)
			}
			if len(result.Files) != 3 || result.Files[0].Lines != 3 || result.Files[0].MatchingLines != 2 ||
				result.Files[1].Status != FileOpenError || result.Files[1].Lines != 0 ||
				result.Files[2].Lines != 2 || result.Files[2].MatchingLines != 1 {
				t.Fatalf("Unexpected file results: %+v", result)
			}
			if countOnly {
				if result.Truncated || len(result.Files[0].Matches) != 0 || len(result.Files[2].Matches) != 0 {
					t.Fatalf("Count-only collected text: %+v", result)
				}
			} else {
				want := []Match{{LineNumber: 2, Text: "ERROR timeout\r"}, {LineNumber: 3, Text: "ERROR again"}}
				if !result.Truncated || !reflect.DeepEqual(result.Files[0].Matches, want) || len(result.Files[2].Matches) != 0 {
					t.Fatalf("Unexpected limited output: %+v", result)
				}
			}
		}
	}
}

func TestGrepCallCopiesBinaryText(t *testing.T) {
	path := writeGrepLog(t, t.TempDir(), "binary.log", "A\x00B\r\n\nОШИБКА")
	options := GrepOptions{Workers: 1, MaxMatches: 10}
	result, err := GrepCall([]string{path}, []string{"\x00B", "ОШИБКА"}, options)
	if err != nil {
		t.Fatal(err)
	}
	if _, err := GrepCall([]string{path}, []string{""}, options); err != nil {
		t.Fatal(err)
	}
	want := []Match{{LineNumber: 1, Text: "A\x00B\r"}, {LineNumber: 3, Text: "ОШИБКА"}}
	if len(result.Files) != 1 || !reflect.DeepEqual(result.Files[0].Matches, want) {
		t.Fatalf("Native text did not survive cleanup: %+v", result)
	}
}

func TestGrepCallValidatesEmptyRequests(t *testing.T) {
	for _, test := range []struct {
		paths    []string
		patterns []string
		options  GrepOptions
	}{
		{nil, nil, GrepOptions{Workers: 1, MaxMatches: 1}},
		{nil, []string{"ERROR"}, GrepOptions{MaxMatches: 1}},
		{nil, []string{"ERROR"}, GrepOptions{Workers: 1}},
		{nil, []string{"\n"}, GrepOptions{Workers: 1, MaxMatches: 1}},
		{[]string{"log\x00other"}, []string{"ERROR"}, GrepOptions{Workers: 1, MaxMatches: 1}},
	} {
		if _, err := GrepCall(test.paths, test.patterns, test.options); err == nil {
			t.Fatalf("Expected invalid request: %+v", test)
		}
	}
	result, err := GrepCall(nil, []string{"ERROR"}, GrepOptions{Workers: 1, MaxMatches: 1})
	if err != nil || len(result.Files) != 0 || result.Truncated {
		t.Fatalf("Empty request failed: %+v, %v", result, err)
	}
}
