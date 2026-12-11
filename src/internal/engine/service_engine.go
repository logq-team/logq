package engine

func HandleHelp() string {
	return "logq --grep [PATTERN] [INPUT] - processing logs by pattern\n" +
		"logq --overview [INPUT] [--all] - count WARN and ERROR (--all - show results for all files)\n" +
		"logq [INPUT_CONFIG] [INPUT] - processing logs with config like a grep\n" +
		"INPUT_CONFIG is a path to yaml config\n" +
		"INPUT is a directory or a tar.gz archive"
}
