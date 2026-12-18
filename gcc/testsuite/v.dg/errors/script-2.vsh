// A .vsh script does not use the types of os without the module's name, as
// with the official compiler.
println(path_separator.len)
f := File{} // { dg-error "unknown" }
println(f)
