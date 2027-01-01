//
//      How a file is started from the command line : see shared/systems/common/runtime/arguments.c.
//
#define START_RULES ".st .msa .stx .zip : -a %s" , \
                    "* : -load %p"
