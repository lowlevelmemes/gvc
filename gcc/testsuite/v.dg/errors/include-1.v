// C headers cannot be included: gvc has no C compiler behind it.
#include <stdio.h> // { dg-error "'#include' is not supported" }

fn main() {}
