// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module os

// is_abs_path reports whether `path` is absolute.
pub fn is_abs_path(path string) bool {
	return path.len > 0 && path[0] == `/`
}

// abs_path returns the absolute form of `path`.
pub fn abs_path(path string) string {
	if path == '' {
		return getwd()
	}
	if is_abs_path(path) {
		return norm_path(path)
	}
	return norm_path(join_path_single(getwd(), path))
}

// join_path joins `base` and `dirs` with path separators.
pub fn join_path(base string, dirs ...string) string {
	mut res := base
	for d in dirs {
		res = join_path_single(res, d)
	}
	return res
}

// join_path_single joins `base` and `elem` with a path separator.
pub fn join_path_single(base string, elem string) string {
	if base == '' {
		return elem
	}
	if elem == '' {
		return base
	}
	if base.ends_with(path_separator) {
		if elem.starts_with(path_separator) {
			return base + elem[1..]
		}
		return base + elem
	}
	if elem.starts_with(path_separator) {
		return base + elem
	}
	return base + path_separator + elem
}

// dir returns everything but the last element of `path`.
pub fn dir(path string) string {
	if path == '' {
		return '.'
	}
	p := path.trim_right(path_separator)
	if p == '' {
		return path_separator
	}
	pos := p.last_index_u8(`/`)
	if pos == -1 {
		return '.'
	}
	if pos == 0 {
		return path_separator
	}
	return p[..pos]
}

// base returns the last element of `path`.
pub fn base(path string) string {
	if path == '' {
		return '.'
	}
	if path == path_separator {
		return path_separator
	}
	p := path.trim_right(path_separator)
	pos := p.last_index_u8(`/`)
	if pos == -1 {
		return p
	}
	return p[pos + 1..]
}

// file_name returns the last element of `path`.
pub fn file_name(path string) string {
	pos := path.last_index_u8(`/`)
	if pos == -1 {
		return path
	}
	return path[pos + 1..]
}

// file_ext returns the extension of the last element of `path`, with its
// dot, or ''.
pub fn file_ext(path string) string {
	name := file_name(path)
	pos := name.last_index_u8(`.`)
	if pos <= 0 {
		return ''
	}
	return name[pos..]
}

// split_path returns the directory, the file name without its extension,
// and the extension of `path`.
pub fn split_path(path string) (string, string, string) {
	d := dir(path)
	name := file_name(path)
	ext := file_ext(path)
	return d, name[..name.len - ext.len], ext
}

// norm_path removes the . elements, the resolvable .. elements and the
// repeated separators of `path`.
pub fn norm_path(path string) string {
	if path == '' {
		return '.'
	}
	abs := is_abs_path(path)
	mut parts := []string{}
	for p in path.split(path_separator) {
		if p == '' || p == '.' {
			continue
		}
		if p == '..' {
			if parts.len > 0 && parts[parts.len - 1] != '..' {
				parts.delete_last()
				continue
			}
			if abs {
				continue
			}
		}
		parts << p
	}
	res := parts.join(path_separator)
	if abs {
		return path_separator + res
	}
	if res == '' {
		return '.'
	}
	return res
}

// to_slash returns `path`, with path separators replaced by slashes.
pub fn to_slash(path string) string {
	return path
}

// from_slash returns `path`, with slashes replaced by path separators.
pub fn from_slash(path string) string {
	return path
}
