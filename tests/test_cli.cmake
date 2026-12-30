# Smoke test for the command line (vvvc.exe on Windows, vvv on Linux).
# Run by CTest; VVVC, TEMPLATE, WORKDIR and IS_WINDOWS are passed with -D.

if(NOT DEFINED VVVC OR NOT DEFINED TEMPLATE OR NOT DEFINED WORKDIR)
	message(FATAL_ERROR "VVVC, TEMPLATE and WORKDIR must be set")
endif()
if(NOT DEFINED IS_WINDOWS)
	if(CMAKE_HOST_WIN32)
		set(IS_WINDOWS TRUE)
	else()
		set(IS_WINDOWS FALSE)
	endif()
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
		message(SEND_ERROR "vvv ${ARGN}: exit ${rc}, expected ${expect}\nstdout: ${out}\nstderr: ${err}")
	endif()
endmacro()

macro(run_shell script exitcode)
	execute_process(COMMAND "${VVVC}" shell "${WORKDIR}/test.vvv" ${ARGN}
		WORKING_DIRECTORY "${WORKDIR}"
		INPUT_FILE "${script}"
		RESULT_VARIABLE rc
		OUTPUT_VARIABLE out
		ERROR_VARIABLE err
		OUTPUT_STRIP_TRAILING_WHITESPACE
		ERROR_STRIP_TRAILING_WHITESPACE)
	if(NOT rc EQUAL ${exitcode})
		message(SEND_ERROR "vvv shell ${ARGN}: exit ${rc}, expected ${exitcode}\nstdout: ${out}\nstderr: ${err}")
	endif()
endmacro()

# restore the empty template
run_cli(0 restore "${TEMPLATE}" "${WORKDIR}/test.vvv")
if(NOT EXISTS "${WORKDIR}/test.vvv")
	message(SEND_ERROR "restore did not create the catalog")
endif()

# catalog a relative volume path from the working directory
run_cli(0 catalog "${WORKDIR}/test.vvv" "vol" --volume-name "TestVol")
if(NOT out MATCHES "2 added")
	message(SEND_ERROR "catalog counts: ${out}")
endif()

# --volume-name is only accepted by the catalog command
run_cli(1 info "${WORKDIR}/test.vvv" --volume-name "Other")
if(NOT err MATCHES "volume-name")
	message(SEND_ERROR "misplaced --volume-name error: ${err}")
endif()

# info json: numeric fields are numbers, the stored path is absolute
run_cli(0 info "${WORKDIR}/test.vvv" "TestVol" --format json)
if(NOT out MATCHES "\"id\": 1,")
	message(SEND_ERROR "info id is not a number: ${out}")
endif()
if(IS_WINDOWS)
	if(NOT out MATCHES "\"path\": \"[A-Za-z]:")
		message(SEND_ERROR "info path is not absolute: ${out}")
	endif()
else()
	if(NOT out MATCHES "\"path\": \"/")
		message(SEND_ERROR "info path is not absolute: ${out}")
	endif()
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

# --separator accepts only ,, tab and |
run_cli(1 export "${WORKDIR}/test.vvv" "TestVol" --separator ";")
if(NOT err MATCHES "separator")
	message(SEND_ERROR "invalid separator error: ${err}")
endif()
run_cli(0 export "${WORKDIR}/test.vvv" "TestVol" --separator "|" --no-headers)
if(NOT out MATCHES "alpha.txt")
	message(SEND_ERROR "pipe separator export missing the file: ${out}")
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

# invalid backup parent directory reports a friendly error, not a raw IBPP exception
run_cli(2 backup "${WORKDIR}/test.vvv" "${WORKDIR}/no-such-dir/out.vvvbk")
if(NOT err MATCHES "Unable to back up the catalog to:")
	message(SEND_ERROR "backup error is not friendly: ${err}")
endif()

# invalid backup source reports a friendly error and leaves no target behind
file(WRITE "${WORKDIR}/notabackup.fbk" "not a firebird backup")
run_cli(2 restore "${WORKDIR}/notabackup.fbk" "${WORKDIR}/broken.vvv")
if(NOT err MATCHES "Unable to restore the catalog from:")
	message(SEND_ERROR "restore error is not friendly: ${err}")
endif()
if(EXISTS "${WORKDIR}/broken.vvv")
	message(SEND_ERROR "failed restore left the target file behind")
endif()

# failed catalog open writes start and exit lines to the log
run_cli(2 info "${WORKDIR}/missing.vvv" --log "${WORKDIR}/fail.log")
file(READ "${WORKDIR}/fail.log" faillog)
if(NOT faillog MATCHES "info: start" OR NOT faillog MATCHES "info: exit 2")
	message(SEND_ERROR "failed open log: ${faillog}")
endif()

# early command line errors are logged too when --log is given
run_cli(1 update "${WORKDIR}/test.vvv" --log "${WORKDIR}/early.log")
file(READ "${WORKDIR}/early.log" earlylog)
if(NOT earlylog MATCHES "update: start" OR NOT earlylog MATCHES "update: exit 1")
	message(SEND_ERROR "missing parameters log: ${earlylog}")
endif()
run_cli(1 info --bogus --log "${WORKDIR}/early2.log")
file(READ "${WORKDIR}/early2.log" early2log)
if(NOT early2log MATCHES "info: start" OR NOT early2log MATCHES "info: exit 1")
	message(SEND_ERROR "parse error log: ${early2log}")
endif()

# scripted shell: logs lines, returns non-zero after a bad command
file(WRITE "${WORKDIR}/cmds.txt" "info --format json\nbogus\n")
run_shell("${WORKDIR}/cmds.txt" 1 --log "${WORKDIR}/shell.log")
file(READ "${WORKDIR}/shell.log" shelllog)
if(NOT shelllog MATCHES "shell: start" OR NOT shelllog MATCHES "info: start"
	OR NOT shelllog MATCHES "info: exit 0" OR NOT shelllog MATCHES "shell: exit 1")
	message(SEND_ERROR "shell log: ${shelllog}")
endif()

# dir is an alias for ls, including the --plain switch
file(WRITE "${WORKDIR}/dircmds.txt" "cd TestVol\ndir --plain\nexit\n")
run_shell("${WORKDIR}/dircmds.txt" 0)
if(NOT out MATCHES "alpha.txt")
	message(SEND_ERROR "dir alias missing the file: ${out}")
endif()

# pwd takes no arguments
file(WRITE "${WORKDIR}/pwdcmds.txt" "pwd extra\nexit\n")
run_shell("${WORKDIR}/pwdcmds.txt" 1)
if(NOT err MATCHES "Usage: pwd")
	message(SEND_ERROR "pwd extra args error: ${err}")
endif()

# double-quoted names in the shell work on every platform
file(MAKE_DIRECTORY "${WORKDIR}/space vol")
file(WRITE "${WORKDIR}/space vol/space file.txt" "space")
run_cli(0 catalog "${WORKDIR}/test.vvv" "space vol" --volume-name "Space Vol")
file(WRITE "${WORKDIR}/spacecmds.txt" "cd \"Space Vol\"\npwd\nexit\n")
run_shell("${WORKDIR}/spacecmds.txt" 0)
if(NOT out MATCHES "Space Vol")
	message(SEND_ERROR "quoted cd did not reach the volume: ${out}")
endif()

if(NOT IS_WINDOWS)
	# POSIX shell quoting also supports single quotes and backslash escapes
	file(WRITE "${WORKDIR}/posixcmds.txt" [=[cd 'Space Vol'
pwd
cd ..
cd Space\ Vol
pwd
exit
]=])
	run_shell("${WORKDIR}/posixcmds.txt" 0)
	if(NOT out MATCHES "Space Vol")
		message(SEND_ERROR "POSIX quoted cd did not reach the volume: ${out}")
	endif()

	# embedded double quotes in a volume name (via completion or backslash escaping)
	file(MAKE_DIRECTORY "${WORKDIR}/quote \"vol\"")
	file(WRITE "${WORKDIR}/quote \"vol\"/quoted.txt" "quoted")
	run_cli(0 catalog "${WORKDIR}/test.vvv" "${WORKDIR}/quote \"vol\"" --volume-name "quote \"vol\"")
	file(WRITE "${WORKDIR}/quotecmds.txt" [=[cd "quote \"vol\""
pwd
exit
]=])
	run_shell("${WORKDIR}/quotecmds.txt" 0)
	if(NOT out MATCHES "quote \"vol\"")
		message(SEND_ERROR "quoted name with a double quote did not work: ${out}")
	endif()
endif()

# compact with a relative catalog path must not report a wx disk-space error
run_cli(0 compact "test.vvv")
if(err MATCHES "Failed to get file system statistics")
	message(SEND_ERROR "relative compact wrote a disk-space error: ${err}")
endif()

# bad option: exit 1, no stdout
run_cli(1 list "${WORKDIR}/test.vvv" --bogus)
if(NOT out STREQUAL "")
	message(SEND_ERROR "bad option wrote to stdout: ${out}")
endif()
