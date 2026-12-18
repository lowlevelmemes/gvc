// A .vsh script uses the public functions and constants of os without the
// module's name, after its own, as V's documentation has it.
fn exists(path string) string {
	return 'own exists'
}

dir := join_path(temp_dir(), 'gvc-script-1-${getpid()}')
mkdir_all(dir)!
write_file(join_path(dir, 'a.txt'), 'hello')!
println(read_file(join_path(dir, 'a.txt'))!)
println(ls(dir)!.filter(it.ends_with('.txt')))
println(exists(dir))
println(path_separator.len)
println(args.len > 0)
rmdir_all(dir)!
println(is_dir(dir))

// { dg-do run }
// { dg-output-file "script-1.out" }
