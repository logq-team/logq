package cppengine

/*
#include "lq_overview.h"
*/
import "C"

type FileStatus int32

const (
	FileOK            FileStatus = C.LQ_FILE_OK
	FileOpenError     FileStatus = C.LQ_FILE_OPEN_ERROR
	FileReadError     FileStatus = C.LQ_FILE_READ_ERROR
	FileInternalError FileStatus = C.LQ_FILE_INTERNAL_ERROR
)
