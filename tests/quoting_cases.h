/* Arguments, and the command line they must be joined into. The Linux tests check
 * that we join them like this. tests/windows/startup.c checks that Windows splits
 * the result back into the same arguments. */
static const struct { const char *args[5], *joined; } quoting_cases[] = {
    { { "one", "two" },             "one two" },
    { { "two words" },              "\"two words\"" },
    { { "", "after empty", "" },    "\"\" \"after empty\" \"\"" },
    { { "a\tb" },                   "\"a\tb\"" },
    { { "say \"hi\"" },             "\"say \\\"hi\\\"\"" },
    { { "\"" },                     "\"\\\"\"" },
    { { "C:\\dir\\" },              "C:\\dir\\" },
    { { "C:\\my dir\\" },           "\"C:\\my dir\\\\\"" },
    { { "a\\\\b c" },               "\"a\\\\b c\"" },
    { { "x\\\"y" },                 "\"x\\\\\\\"y\"" },
    { { "end \\\\", "next" },       "\"end \\\\\\\\\" next" },
    { { "'single'", "^", "%" },     "'single' ^ %" },
};
#define QUOTING_CASES (sizeof quoting_cases / sizeof *quoting_cases)
