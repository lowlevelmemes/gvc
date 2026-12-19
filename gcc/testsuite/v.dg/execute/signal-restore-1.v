// The handler that os.signal_opt returns can be put back, also when it is the
// system's default, or when the program was started with the signal ignored.
import os
import time

fn child(sig os.Signal, name string) {
	prev := os.signal_opt(sig, fn (s os.Signal) {
		println('handled ${s}')
	}) or { panic(err) }
	os.execute('kill -${name} ${os.getpid()}')
	time.sleep(20 * time.millisecond)
	os.signal_opt(sig, prev) or { panic(err) }
	os.flush()
	os.execute('kill -${name} ${os.getpid()}')
	time.sleep(20 * time.millisecond)
	println('survived')
}

fn main() {
	if os.args.len > 1 {
		match os.args[1] {
			'HUP' { child(.hup, 'HUP') }
			'USR1' { child(.usr1, 'USR1') }
			else { child(.xcpu, 'XCPU') }
		}
		return
	}
	exe := os.quoted_path(os.executable())
	// Shells may say what ended the program.
	for name in ['USR1', 'XCPU'] {
		r := os.execute('${exe} ${name}')
		lines := r.output.split_into_lines()
		println('${name}: ${lines[0]}, survived: ${'survived' in lines}, killed: ${r.exit_code != 0}')
	}
	r := os.execute('trap "" HUP; ${exe} HUP')
	println('HUP: ${r.output.trim_space().replace('\n', ', ')}, exit ${r.exit_code}')
}

// { dg-output-file "signal-restore-1.out" }
