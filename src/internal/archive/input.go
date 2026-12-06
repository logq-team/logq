package archive

import (
	"fmt"
	"io/fs"
	"os"
	"path/filepath"
)

type Input struct {
	Root      string
	Files     []string
	temporary bool
}

func OpenInput(path string) (Input, error) {
	info, err := os.Stat(path)
	if err != nil {
		return Input{}, err
	}
	if info.Mode().IsRegular() {
		root, files, err := UnpackArchive(path)
		return Input{Root: root, Files: files, temporary: true}, err
	}
	if !info.IsDir() {
		return Input{}, fmt.Errorf("expected a directory or tar.gz archive: %s", path)
	}

	root, err := filepath.EvalSymlinks(path)
	if err != nil {
		return Input{}, err
	}
	input := Input{Root: root}
	err = filepath.WalkDir(root, func(path string, entry fs.DirEntry, err error) error {
		if err != nil {
			return err
		}
		if entry.Type().IsRegular() {
			input.Files = append(input.Files, path)
		}
		return nil
	})
	return input, err
}

func (input Input) Close() error {
	if input.temporary {
		return os.RemoveAll(input.Root)
	}
	return nil
}
