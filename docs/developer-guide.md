# Developer guide

This page explains how the project is structured and hopefully gives a quick
tour so that any new developer understands how to make and deploy any
maintenance or new features. However, this mostly provides understanding; for a
practical guide to get the project compiled see the [README.md](../README.md).

This page tries to start explaining from less-technical higher level and go down
into the programming technical details.


## Build process overview

This is a C++ project that produces 2 binaries: vcf-validator and
vcf-assembly-checker. The build is done with CMake (file
[CMakeLists.txt](../CMakeLists.txt)) for Linux, Windows and macOS. There are
scripts to help installing the dependencies
([install_dependencies.sh](../install_dependencies.sh)) for Linux and
[install_dependencies.bat](../install_dependencies.bat) for Windows).

We use GitHub Actions ([.github/workflows/build.yml](../.github/workflows/build.yml))
to build and run the tests on Linux, macOS (Intel and ARM) and Windows for every
Pull Request and every push to master, and to generate the binaries from tags
that we upload to the releases page
(https://github.com/EBIvariation/vcf-validator/releases).

The Windows binaries are compiled with clang-cl rather than the MSVC compiler:
the MSVC optimiser takes hours on the large Ragel-generated parsers instantiated
in [src/vcf/validator.cpp](../src/vcf/validator.cpp). When building with MSVC
anyway, CMakeLists.txt compiles that one file without optimisation.

### Deploying

Once we tag a commit in master and push the tag, GitHub Actions builds the
binaries for all platforms and creates a draft release with all of them
attached (`vcf_validator_linux`, `vcf_validator_macos_x64`,
`vcf_validator_macos_arm64`, `vcf_validator.exe`, and the same for
`vcf_assembly_checker`).


## Compilation architecture

This image is a summary of the compilation process from source code to
executable binaries:

![architecture image](img/VCF-validator-architecture.png)

In case of dependent libraries being installed in non-standard paths,
update LIBRARY_PATH as shown below
  'export LIBRARY_PATH=$LIBRARY_PATH:<path to required library's libpath>'

The role of Ragel in this project is explained further below.

## Code structure

As opposed to java projects where interfaces and implementations are often put
in the same packages, it's not uncommon in C and C++ to separate headers (.hpp)
and implementation (.cpp) files. In this project the headers are in
[`inc/`](../inc/) and the implementation in [`src/`](../src/). Both the tests
source code and the test data is in [`test/`](../test/).

Java packages are roughly equivalent to C++ namespaces. However, in C++ the
namespaces and the folders do not need to match. In this project we use
different namespaces (and matching folders) for different topics: vcf, fasta,
assembly_report, util.

The programs' entry points (the `main()`s) are
[src/validator_main.cpp](../src/validator_main.cpp) and
[src/assembly_checker_main.cpp](../src/assembly_checker_main.cpp).

## Features' location

If you need to change something in this project you need to understand what
features there are, and where are they implemented.

### VCF Validator features

The VCF Validator is the main program of this project and it performs syntax and
semantic checks on a given (possibly compressed) VCF.

After parsing the input VCF, the semantic checks are performed on a C++ model of
VCF (including the metadata section), and `Error` classes (related among
themselves by hierarchical inheritance) are used to represent different types of
possible errors.

Based on those `Error`s, the program can produce human-readable reports.
The level of checks can be configured, from doing just a quick syntax check, to
raise warnings of suspicious details.

#### Compression

A tricky but not complex step is to decompress on the fly the VCF if needed.
See [inc/vcf/compression.hpp](../inc/vcf/compression.hpp).

#### Syntax checks - Ragel

[Ragel](http://www.colm.net/open-source/ragel/) is a library to create
regex-powered parsers. In a language similar to
[BNF](https://en.wikipedia.org/wiki/Backus%E2%80%93Naur_form), we have defined
the grammar of VCF.

The common and basic definitions are in
[src/vcf/vcf.ragel](../src/vcf/vcf.ragel), and then the parts that differ
between versions are defined in
[src/vcf/vcf_v41.ragel](../src/vcf/vcf_v41.ragel),
[src/vcf/vcf_v42.ragel](../src/vcf/vcf_v42.ragel),
[src/vcf/vcf_v43.ragel](../src/vcf/vcf_v43.ragel),
[src/vcf/vcf_v44.ragel](../src/vcf/vcf_v44.ragel) and
[src/vcf/vcf_v45.ragel](../src/vcf/vcf_v45.ragel).

Those files not only describe the regex that define the syntax, they also define
the points of the grammar where the semantic checks are injected.

Those files are transpiled with Ragel into C code with the next commands:
```
ragel -G2 src/vcf/vcf_v41.ragel -o inc/vcf/validator_detail_v41.hpp
ragel -G2 src/vcf/vcf_v42.ragel -o inc/vcf/validator_detail_v42.hpp
ragel -G2 src/vcf/vcf_v43.ragel -o inc/vcf/validator_detail_v43.hpp
ragel -G2 src/vcf/vcf_v44.ragel -o inc/vcf/validator_detail_v44.hpp
ragel -G2 src/vcf/vcf_v45.ragel -o inc/vcf/validator_detail_v45.hpp
```

#### VCF parsing, policies and file structure

Now, we have the generated code by ragel that parses the VCF, but how is that
code called if we start at `main()`?

At the end of the src/vcf/vcf_v*.ragel files we tell Ragel to put the parser as
implementation of the ParserImpl class, which is defined in
[inc/vcf/validator.hpp](../inc/vcf/validator.hpp). In that file we declare the
parsing classes, some functions to kickstart the parsing, and the plugging of
the policies into the parsers.

After Ragel has parsed each VCF line, the policies are the way to configure the
Parser classes for the level of semantic checks:

- [inc/vcf/parse_policy.hpp](../inc/vcf/parse_policy.hpp) declares the policy of
  either storing the result of parsing into the VCF C++ model, or just forget
  the data if the user only wants to check syntax. The model for each VCF line
  is a MetaEntry or a Record (defined in
  [inc/vcf/file_structure.hpp](../inc/vcf/file_structure.hpp)).

- [inc/vcf/optional_policy.hpp](../inc/vcf/optional_policy.hpp) declares the
  policy of whether to check also for warnings, or just errors. Warnings usually
  flag weird things that are compliant with the spec but that you wouldn't expect
  from a reasonable VCF.

- [inc/vcf/error_policy.hpp](../inc/vcf/error_policy.hpp) declares the policy to
  stop on the first error, or read the whole VCF and produce a report.


#### Semantic checks

Once we have a Record containing the information of a line (chromosome,
position, alleles, INFO and GT columns, etc.), some more functions are called to
check the consistency of the data, also in relation to the definitions in the
metadata section of the VCF.

Some of these functions are part of the policies. For instance, the check that
each sample only appears once and the check that the contigs and positions are
sorted are both implemented in
[src/vcf/store_parse_policy.cpp](../src/vcf/store_parse_policy.cpp). The
semantic checks that are warnings are implemented in
[src/vcf/validate_optional_policy.cpp](../src/vcf/validate_optional_policy.cpp).

A notable exception is the check for duplicate variants, which, for pragmatic
reasons, was done in vcf.ragel (search `action record_end {`). The check for
duplicate variants uses a [RecordCache](../inc/vcf/record_cache.hpp) to compare
nearby variants, and this in turn uses a naive
[normalizer](../inc/vcf/normalizer.hpp) that removes redundant context bases
from the alleles and tweaks the position accordingly, but doesn't do full
realignment using the reference sequence.


#### Reporting

Once an error or a warning is detected, an exception is thrown from the
appropiate class in [inc/vcf/Error.hpp](../inc/vcf/Error.hpp). We take advantage
of polymorphism when we catch those exceptions in vcf.ragel (again, search for
`action record_end`).

If the policy to report the errors is in use, the parser has the list of
report writers the user requested. These can be any combination of
[simple report](../inc/vcf/record.hpp) and
[summaryreport](../inc/vcf/summary_report_writer.hpp).


### VCF assembly checker

This program is much simpler than the validator. It's mostly about getting the
reference sequence from a FASTA file and comparing it to the REF allele of each
line in a VCF.

This is done in [inc/vcf/assembly_checker.hpp](../inc/vcf/assembly_checker.hpp)
and its implementation file
[src/vcf/assembly_checker.cpp](../src/vcf/assembly_checker.cpp), with the help
of some FASTA utilities in [inc/fasta/](../inc/fasta).

There are 3 ways to retrieve FASTA files:

- The user provides a file.
- The VCF contains a `##reference` which we use to download a FASTA from ENA.
- The VCF contains `##contig` entries and we use those contig accessions to
  download individual sequences.

There's also limited support to use assembly reports
([inc/assembly_report/assembly_report.hpp](../inc/assembly_report/assembly_report.hpp))
and translate between synonym contig names/accessions in case the nomenclature
in the VCF and in the FASTA don't match.

## Testing

Testing is performed with [Catch](https://github.com/catchorg/Catch2) in the
[`test/`](../test/) folder. The folders test/vcf/, test/fasta/ and
test/assembly_report/ contain test source code, and test/input_files contain a
medium-sized set of correct and wrong VCFs that are used in the tests.

The parser tests in [`test/vcf/parser_test.cpp`](../test/vcf/parser_test.cpp)
read their VCFs from `test/input_files/vcf/`, which has one folder for each way
a file is used:

- `vcf/templates/{passed,failed,evidence/...}/`: templates. The first line of a
  template lists the versions it applies to, e.g. `##fileformat=VCFv{4.3,4.4,4.5}`,
  or `##fileformat=VCFv{4.5}` for a test that only applies to one version. For
  each listed version the tests replace that line with `##fileformat=VCFv4.3`,
  `##fileformat=VCFv4.4`, ... and validate the result in memory.
- `vcf/verbatim/{passed,failed}/`: files that test the `##fileformat` line
  itself (missing, malformed, empty file). They are validated once and never
  modified. The validator picks the version from the file content, not from the
  folder.
- `vcf/verbatim/compressed_files/`: compressed inputs, tested byte for byte
  in [`test/vcf/compressed_file_test.cpp`](../test/vcf/compressed_file_test.cpp).
  `non_readable/` holds unsupported compressions, which must be rejected.
  `readable/{passed,failed}/` holds gzip and bzip2 files, which must be
  decompressed and then pass or fail. Compression is handled before the version
  is read, so there is one set for all versions.

To add a test, add one file to `vcf/templates/` and list every version whose
behaviour it describes. Don't copy it per version. Only use `vcf/verbatim/` when
the bytes themselves are under test.

Inputs that don't depend on the VCF version have their own folders:
`test/input_files/assembly_checker/` (one folder per case, holding
`<case>.vcf` and `<case>.fa`, see
[`test/vcf/assembly_checker_integration_test.cpp`](../test/vcf/assembly_checker_integration_test.cpp)),
`test/input_files/fasta/` and `test/input_files/assembly_report/`. There are no
per-version folders, and the tests don't read any: a VCF placed in a folder such
as `test/input_files/v4.5/` would be ignored. Use a single-version template
instead.