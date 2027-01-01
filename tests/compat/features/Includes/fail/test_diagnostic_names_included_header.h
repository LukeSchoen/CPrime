// A quoted include resolved beside the case file.  The error on the next line
// must be reported against this header, not the translation unit that
// includes it.

int broken_in_header = missing_name_in_included_header;
