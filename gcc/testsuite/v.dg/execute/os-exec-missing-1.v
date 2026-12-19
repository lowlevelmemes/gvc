// Programs that cannot be run are errors, and differ from programs that exit
// with 127, as shells do for them.
import os

fn run(args []string) {
	r := os.exec(args)
	println('${r.exit_code} `${r.output.trim_space()}`')
}

fn command(args []string) {
	mut c := os.start_new_command_args(args) or {
		println('not started: ${err}')
		return
	}
	for !c.eof {
		line := c.read_line()
		if line != '' {
			println('line: ${line}')
		}
	}
	c.close() or { println('closed: ${err}') }
	println('exit ${c.exit_code}')
}

fn main() {
	base := os.join_path(os.temp_dir(), 'gvc_exec_${os.getpid()}')
	os.mkdir_all(base)!
	defer {
		os.rmdir_all(base) or {}
	}
	os.chdir(base)!
	os.write_file('plain', 'echo no')!
	os.chmod('plain', 0o644)!
	for args in [['no_such_program_xyz'], ['/nonexistent/x', 'a'], ['./plain'],
		['sh', '-c', 'echo out; echo err >&2; exit 127'], ['sh', '-c', 'exit 3'],
		['echo', 'a b', 'c']] {
		run(args)
		command(args)
	}
	os.exec_opt(['no_such_program_xyz']) or { println('exec_opt: ${err}') }
	// Many in a row leave no children or files behind.
	mut failed := 0
	for _ in 0 .. 2000 {
		if os.exec(['no_such_program_xyz']).exit_code == -1 {
			failed++
		}
	}
	println(failed)
	run(['echo', 'still runs'])
}

// { dg-output-file "os-exec-missing-1.out" }
