package engine

import (
	"testing"

	"github.com/stretchr/testify/require"
)

func TestPrepareRequestForGrep(t *testing.T) {
	tests := []struct {
		name        string
		args        []string
		want        GrepRequest
		errHappened bool
	}{
		{
			name: "Example: pattern and archive",
			args: []string{"ERROR", "logs.tar.gz"},
			want: GrepRequest{
				ArchiveNamePrepared: true,
				ArchiveName:         "logs.tar.gz",
				PatternPrepared:     true,
				PatternStrings:      []string{"ERROR"},
			},
		},
		{
			name: "Example: line numbers",
			args: []string{"-n", "ERROR", "logs.tar.gz"},
			want: GrepRequest{
				ArchiveNamePrepared: true,
				ArchiveName:         "logs.tar.gz",
				PatternPrepared:     true,
				PatternStrings:      []string{"ERROR"},
				LineNumFlag:         true,
			},
		},
		{
			name: "Example: count only",
			args: []string{"-c", "ERROR", "logs.tar.gz"},
			want: GrepRequest{
				ArchiveNamePrepared: true,
				ArchiveName:         "logs.tar.gz",
				PatternPrepared:     true,
				PatternStrings:      []string{"ERROR"},
				CountOnlyFlag:       true,
			},
		},
		{
			name: "Example: line numbers and max matches",
			args: []string{"-n", "--max-matches", "50", "ERROR", "logs.tar.gz"},
			want: GrepRequest{
				ArchiveNamePrepared: true,
				ArchiveName:         "logs.tar.gz",
				PatternPrepared:     true,
				PatternStrings:      []string{"ERROR"},
				LineNumFlag:         true,
				MaxMatchesPrepared:  true,
				MaxMatchesFlag:      50,
			},
		},
		{
			name: "Workers alongside grep options",
			args: []string{"-c", "--workers", "4", "ERROR", "logs.tar.gz"},
			want: GrepRequest{
				ArchiveNamePrepared: true,
				ArchiveName:         "logs.tar.gz",
				PatternPrepared:     true,
				PatternStrings:      []string{"ERROR"},
				CountOnlyFlag:       true,
				Workers:             4,
			},
		},
		{
			name:        "Worker count exceeds the engine range",
			args:        []string{"--workers=4294967296", "ERROR", "logs.tar.gz"},
			errHappened: true,
		},
		{
			name: "Alternation",
			args: []string{"ERROR|WARN|WARNING", "logs.tar.gz"},
			want: GrepRequest{
				ArchiveNamePrepared: true,
				ArchiveName:         "logs.tar.gz",
				PatternPrepared:     true,
				PatternStrings:      []string{"ERROR", "WARN", "WARNING"},
			},
		},
		{
			name:        "Flags after pattern are rejected",
			args:        []string{"ERROR", "-n", "-c", "logs.tar.gz"},
			errHappened: true,
		},
		{
			name: "Count only allows zero max matches",
			args: []string{"-c", "--max-matches", "0", "ERROR", "logs.tar.gz"},
			want: GrepRequest{
				ArchiveNamePrepared: true,
				ArchiveName:         "logs.tar.gz",
				PatternPrepared:     true,
				PatternStrings:      []string{"ERROR"},
				CountOnlyFlag:       true,
				MaxMatchesPrepared:  true,
				MaxMatchesFlag:      0,
			},
		},
		{
			name:        "No arguments",
			args:        []string{},
			errHappened: true,
		},
		{
			name:        "Missing pattern",
			args:        []string{"-n", "-c"},
			errHappened: true,
		},
		{
			name:        "Missing archive",
			args:        []string{"-n", "ERROR"},
			errHappened: true,
		},
		{
			name:        "Archive must be last",
			args:        []string{"ERROR", "logs.tar.gz", "extra"},
			errHappened: true,
		},
		{
			name:        "Duplicate count flag",
			args:        []string{"-c", "-c", "ERROR", "logs.tar.gz"},
			errHappened: true,
		},
		{
			name:        "Duplicate line number flag",
			args:        []string{"-n", "-n", "ERROR", "logs.tar.gz"},
			errHappened: true,
		},
		{
			name:        "Duplicate max matches flag",
			args:        []string{"--max-matches", "5", "--max-matches", "10", "ERROR", "logs.tar.gz"},
			errHappened: true,
		},
		{
			name:        "Missing max matches value",
			args:        []string{"--max-matches"},
			errHappened: true,
		},
		{
			name:        "Invalid max matches value",
			args:        []string{"--max-matches", "many", "ERROR", "logs.tar.gz"},
			errHappened: true,
		},
		{
			name:        "Negative max matches value",
			args:        []string{"--max-matches", "-1", "ERROR", "logs.tar.gz"},
			errHappened: true,
		},
		{
			name:        "Zero max matches without count only",
			args:        []string{"--max-matches", "0", "ERROR", "logs.tar.gz"},
			errHappened: true,
		},
		{
			name: "Non English pattern",
			args: []string{"ОШИБКА", "logs.tar.gz"},
			want: GrepRequest{
				ArchiveNamePrepared: true,
				ArchiveName:         "logs.tar.gz",
				PatternPrepared:     true,
				PatternStrings:      []string{"ОШИБКА"},
			},
		},
		{
			name: "Digit in pattern",
			args: []string{"ERROR2", "logs.tar.gz"},
			want: GrepRequest{
				ArchiveNamePrepared: true,
				ArchiveName:         "logs.tar.gz",
				PatternPrepared:     true,
				PatternStrings:      []string{"ERROR2"},
			},
		},
		{
			name: "Spaces and punctuation in pattern",
			args: []string{"connection refused: code=503!", "logs.tar.gz"},
			want: GrepRequest{
				ArchiveNamePrepared: true,
				ArchiveName:         "logs.tar.gz",
				PatternPrepared:     true,
				PatternStrings:      []string{"connection refused: code=503!"},
			},
		},
		{
			name: "Quotes are literal pattern characters",
			args: []string{"\"ERROR|WARN\"", "logs.tar.gz"},
			want: GrepRequest{
				ArchiveNamePrepared: true,
				ArchiveName:         "logs.tar.gz",
				PatternPrepared:     true,
				PatternStrings:      []string{"\"ERROR", "WARN\""},
			},
		},
		{
			name:        "Too many arguments",
			args:        []string{"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11"},
			errHappened: true,
		},
	}

	for _, testCase := range tests {
		t.Run(testCase.name, func(t *testing.T) {
			got, err := PrepareRequestForGrep(testCase.args)
			if testCase.errHappened {
				require.Error(t, err)
				require.Nil(t, got)
				return
			}

			require.NoError(t, err)
			require.Equal(t, &testCase.want, got)
		})
	}
}

func TestPrepareRequestForOverview(t *testing.T) {
	tests := []struct {
		name        string
		args        []string
		want        OverviewRequest
		errHappened bool
	}{
		{
			name: "Archive only",
			args: []string{"logs.tar.gz"},
			want: OverviewRequest{ArchiveName: "logs.tar.gz"},
		},
		{
			name: "Show all files",
			args: []string{"logs.tar.gz", "--all"},
			want: OverviewRequest{ArchiveName: "logs.tar.gz", AllOption: true},
		},
		{
			name: "Show all files with an inline worker count",
			args: []string{"logs", "--all", "--workers=4"},
			want: OverviewRequest{ArchiveName: "logs", AllOption: true, Workers: 4},
		},
		{
			name: "Workers before another option",
			args: []string{"logs", "--workers", "1", "--all"},
			want: OverviewRequest{ArchiveName: "logs", AllOption: true, Workers: 1},
		},
		{
			name:        "Missing worker count",
			args:        []string{"logs", "--workers"},
			errHappened: true,
		},
		{
			name:        "Zero workers",
			args:        []string{"logs", "--workers=0"},
			errHappened: true,
		},
		{
			name:        "Duplicate all flag",
			args:        []string{"logs.tar.gz", "--all", "--all"},
			errHappened: true,
		},
		{
			name:        "Unknown flag",
			args:        []string{"logs.tar.gz", "--unknown"},
			errHappened: true,
		},
		{
			name:        "Too many arguments",
			args:        []string{"logs.tar.gz", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"},
			errHappened: true,
		},
	}

	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			got, err := PrepareRequestForOverview(tt.args)
			if tt.errHappened {
				require.Error(t, err)
				require.Nil(t, got)
				return
			}

			require.NoError(t, err)
			require.Equal(t, &tt.want, got)
		})
	}
}
