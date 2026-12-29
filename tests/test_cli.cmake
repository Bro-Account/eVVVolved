# Smoke test for the Windows console command line (vvvc.exe).
# Run by CTest; VVVC, TEMPLATE and WORKDIR are passed with -D.

if(NOT DEFINED VVVC OR NOT DEFINED TEMPLATE OR NOT DEFINED WORKDIR)
	message(FATAL_ERROR "VVVC, TEMPLATE and WORKDIR must be set")
endif()

file(REMOVE_RECURSE "${WORKDIR}")
file(MAKE_DIRECTORY "${WORKDIR}/vol/sub")
file(WRITE "${WORKDIR}/vol/alpha.txt" "alpha")
file(WRITE "${WORKDIR}/vol/sub/beta.txt" "beta!")

macro(run_cli expect)
	execute_process(COMMAND "${VVVC}" ${ARGN}
		WORKING_DIRECTORY "${WORKDIR}"
		RESULT_VARIABLE rc
		OUTPUT_VARIABLE out
		ERROR_VARIABLE err
		OUTPUT_STRIP_TRAILING_WHITESPACE
		ERROR_STRIP_TRAILING_WHITESPACE)
	if(NOT rc EQUAL ${expect})
		message(SEND_ERROR "vvvc ${ARGN}: exit ${rc}, expected ${expect}\nstdout: ${out}\nstderr: ${err}")
	endif()
endmacro()

# restore the empty template
run_cli(0 restore "${TEMPLATE}" "${WORKDIR}/test.vvv")
if(NOT EXISTS "${WORKDIR}/test.vvv")
	message(SEND_ERROR "restore did not create the catalog")
endif()

# catalog a relative volume path from the working directory
run_cli(0 catalog "${WORKDIR}/test.vvv" "vol" --name "TestVol")
if(NOT out MATCHES "2 added")
	message(SEND_ERROR "catalog counts: ${out}")
endif()

# info json: numeric fields are numbers, the stored path is absolute
run_cli(0 info "${WORKDIR}/test.vvv" "TestVol" --format json)
if(NOT out MATCHES "\"id\": 1,")
	message(SEND_ERROR "info id is not a number: ${out}")
endif()
if(NOT out MATCHES "\"path\": \"[A-Za-z]:")
	message(SEND_ERROR "info path is not absolute: ${out}")
endif()
if(NOT out MATCHES "\"totalSpaceBytes\": [0-9]+")
	message(SEND_ERROR "info space is not a number: ${out}")
endif()

# info csv: numeric values are not quoted
run_cli(0 info "${WORKDIR}/test.vvv" "TestVol" --format csv)
if(NOT out MATCHES "\"id\",1")
	message(SEND_ERROR "info csv id is not a plain number: ${out}")
endif()

# detailed list json: size numbers, null folder size, modification time
run_cli(0 list "${WORKDIR}/test.vvv" "TestVol" --folders --format json)
if(NOT out MATCHES "\"size\": null")
	message(SEND_ERROR "list json folder size is not null: ${out}")
endif()
if(NOT out MATCHES "\"size\": 5")
	message(SEND_ERROR "list json file size missing: ${out}")
endif()
if(NOT out MATCHES "\"modified\": \"[0-9][0-9][0-9][0-9]-")
	message(SEND_ERROR "list json modified missing: ${out}")
endif()

# plain list: names/paths only, no size/date columns
run_cli(0 list "${WORKDIR}/test.vvv" "TestVol" --plain)
if(NOT out MATCHES "alpha.txt")
	message(SEND_ERROR "plain list missing the file: ${out}")
endif()
if(out MATCHES "<DIR>" OR out MATCHES "[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]")
	message(SEND_ERROR "plain list has detailed columns: ${out}")
endif()

# --plain cannot be combined with a machine format; errors leave stdout empty
run_cli(1 list "${WORKDIR}/test.vvv" "TestVol" --plain --format json)
if(NOT out STREQUAL "")
	message(SEND_ERROR "failed list wrote to stdout: ${out}")
endif()

# export error must not truncate an existing output file
file(WRITE "${WORKDIR}/keep.csv" "KEEP")
run_cli(2 export "${WORKDIR}/test.vvv" "NoSuchVolume" --output "${WORKDIR}/keep.csv")
file(READ "${WORKDIR}/keep.csv" kept)
if(NOT kept STREQUAL "KEEP")
	message(SEND_ERROR "failed export changed the output file: ${kept}")
endif()

# valid export
run_cli(0 export "${WORKDIR}/test.vvv" "TestVol" --output "${WORKDIR}/out.csv")
file(READ "${WORKDIR}/out.csv" exported)
if(NOT exported MATCHES "alpha.txt")
	message(SEND_ERROR "export output missing the file: ${exported}")
endif()

# failed catalog open writes start and exit lines to the log
run_cli(2 info "${WORKDIR}/missing.vvv" --log "${WORKDIR}/fail.log")
file(READ "${WORKDIR}/fail.log" faillog)
if(NOT faillog MATCHES "info: start" OR NOT faillog MATCHES "info: exit 2")
	message(SEND_ERROR "failed open log: ${faillog}")
endif()

# scripted shell: logs lines, returns non-zero after a bad command
file(WRITE "${WORKDIR}/cmds.txt" "info --format json\nbogus\n")
execute_process(COMMAND "${VVVC}" shell "${WORKDIR}/test.vvv" --log "${WORKDIR}/shell.log"
	WORKING_DIRECTORY "${WORKDIR}"
	INPUT_FILE "${WORKDIR}/cmds.txt"
	RESULT_VARIABLE rc
	OUTPUT_VARIABLE out
	ERROR_VARIABLE err
	OUTPUT_STRIP_TRAILING_WHITESPACE
	ERROR_STRIP_TRAILING_WHITESPACE)
if(NOT rc EQUAL 1)
	message(SEND_ERROR "scripted shell exit ${rc}, expected 1\nstdout: ${out}\nstderr: ${err}")
endif()
file(READ "${WORKDIR}/shell.log" shelllog)
if(NOT shelllog MATCHES "shell: start" OR NOT shelllog MATCHES "info: start"
	OR NOT shelllog MATCHES "info: exit 0" OR NOT shelllog MATCHES "shell: exit 1")
	message(SEND_ERROR "shell log: ${shelllog}")
endif()

# dir is an alias for ls, including the --plain switch
file(WRITE "${WORKDIR}/dircmds.txt" "cd TestVol\ndir --plain\nexit\n")
execute_process(COMMAND "${VVVC}" shell "${WORKDIR}/test.vvv"
	WORKING_DIRECTORY "${WORKDIR}"
	INPUT_FILE "${WORKDIR}/dircmds.txt"
	RESULT_VARIABLE rc
	OUTPUT_VARIABLE out
	ERROR_VARIABLE err
	OUTPUT_STRIP_TRAILING_WHITESPACE
	ERROR_STRIP_TRAILING_WHITESPACE)
if(NOT rc EQUAL 0)
	message(SEND_ERROR "dir alias shell exit ${rc}\\nstdout: ${out}\\nstderr: ${err}")
endif()
if(NOT out MATCHES "alpha.txt")
	message(SEND_ERROR "dir alias missing the file: ${out}")
endif()

# bad option: exit 1, no stdout
run_cli(1 list "${WORKDIR}/test.vvv" --bogus)
if(NOT out STREQUAL "")
	message(SEND_ERROR "bad option wrote to stdout: ${out}")
endif()
