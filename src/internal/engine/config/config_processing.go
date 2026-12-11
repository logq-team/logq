package config

import (
	"fmt"
	"os"

	"gopkg.in/yaml.v3"
)

type GrepConfig struct {
	Sections map[string]ParseSection `yaml:"sections"`
}

type ParseSection struct {
	CountOnly   bool     `yaml:"count_only"`
	ShowLine    bool     `yaml:"show_line"`
	MaxMatches  int      `yaml:"max_matches"`
	ContainsAll []string `yaml:"contains_all"`
}

/*
config example:

sections:

	section1:
	  count_only: true
	  contains_all:
	    - "[ERROR]"
	    - "Socket /var/run/ovn/ovnnb_db.sock not found"
	section2:
	  max_matches: 100
	  show_line: true
	  contains_all:
	    - "unix:/var/run/ovn/ovnnb_db.sock"
	    - "connection attempt failed"
*/
func PrepareConfig(configPath string) (*GrepConfig, error) {
	data, err := os.ReadFile(configPath)
	if err != nil {
		return nil, fmt.Errorf("Error while parsing yaml: %w\n", err)
	}

	var cfg GrepConfig
	err = yaml.Unmarshal(data, &cfg)
	if err != nil {
		return nil, fmt.Errorf("Error while parsing yaml: %w\n", err)
	}

	return &cfg, nil
}
