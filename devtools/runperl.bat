
rem src\devtools\runperl is used by makefiles and .vpc files when it wants to run Perl
rem It's used to abstract differences in launching Perl between Windows, Linux, and Cygwin

perl %*
