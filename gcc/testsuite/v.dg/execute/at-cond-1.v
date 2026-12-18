// { dg-output-file "at-cond-1.out" }
// @MOD and @OS in compile-time conditions outside functions.
$if @MOD == 'main' {
	const in_main = true
} $else {
	const in_main = false
}

$if @OS == 'no-such-os' {
	const os_known = 'no'
} $else $if @OS != '' {
	const os_known = 'yes'
} $else {
	const os_known = 'empty'
}

fn main() {
	println(in_main)
	println(os_known)
	$if @FN == 'main' {
		println('in main')
	}
}
