package engine

func HandleHelp() string {
	return "logq --grep [PATTERN] [INPUT] - processing logs by pattern\n" +
		"logq --overview [INPUT] [--all] - count WARN and ERROR (--all - show results for all files)\n" +
		"INPUT is a directory or a tar.gz archive" + "\n" +
		"logq --diagnose --config PROFILE.yaml [--workers N] [--timings] ARCHIVE.tar.gz"
}
