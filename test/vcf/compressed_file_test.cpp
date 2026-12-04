/**
 * Copyright 2017 EMBL - European Bioinformatics Institute
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <fstream>

#include "catch/catch.hpp"
#include "parser_test_aux.hpp"

#include "vcf/validator.hpp"

namespace ebi
{
  // Compression is detected and decoded before the VCF version is read, so one set of compressed files is enough.
  // They are tested byte for byte, so they live in the verbatim folder rather than being templates.
  const auto compressed_folder = boost::filesystem::path(test_inputs::input_root) / test_inputs::verbatim_folder
                                 / "compressed_files";

  std::vector<boost::filesystem::path> list_files_in(const std::vector<boost::filesystem::path> &folders)
  {
      std::vector<boost::filesystem::path> files;
      for (auto &folder : folders) {
          auto in_folder = test_inputs::list_files(folder);
          files.insert(files.end(), in_folder.begin(), in_folder.end());
      }
      return files;
  }

  TEST_CASE("Tests for compressed files", "[compressed]")
  {
      auto non_readable = compressed_folder / "non_readable";
      auto readable_passed = compressed_folder / "readable" / "passed";
      auto readable_failed = compressed_folder / "readable" / "failed";

      SECTION("File with extensions of compressed files")
      {
          for (auto &path : list_files_in({non_readable, readable_passed, readable_failed}))
          {
              SECTION(path.string())
              {
                  CHECK(vcf::get_compression_from_extension(path.string()) != vcf::NO_EXT);
              }
          }
      }

      SECTION("Compressed file streams")
      {
          std::vector<char> line;
          line.reserve(ebi::vcf::default_line_buffer_size);

          for (auto &path : list_files_in({non_readable, readable_passed, readable_failed}))
          {
              std::ifstream input{path.string()};
              ebi::util::readline(input, line);
              CHECK(vcf::get_compression_from_magic_num(line) != vcf::NO_EXT);
          }
      }

      SECTION("Compressed files that can't be read")
      {
          for (auto &path : list_files_in({non_readable}))
          {
              SECTION(path.string())
              {
                  CHECK_THROWS_AS(is_valid(path.string()), std::invalid_argument);
              }
          }
      }

      SECTION("Passed compressed files")
      {
          for (auto &path : list_files_in({readable_passed}))
          {
              SECTION(path.string())
              {
                  // TODO: make the validity check work in windows
#ifdef _WIN32
                  CHECK_NOTHROW(is_valid(path.string()));
#else
                  CHECK(is_valid(path.string()));
#endif // _WIN32
              }
          }
      }

      SECTION("Failed compressed files")
      {
          for (auto &path : list_files_in({readable_failed}))
          {
              SECTION(path.string())
              {
                  CHECK_FALSE(is_valid(path.string()));
              }
          }
      }
  }

  TEST_CASE("Tests for non-compressed files", "[non-compressed]")
  {
      // Every plain VCF used by the parser tests: the templates and the verbatim files
      auto templates = boost::filesystem::path(test_inputs::input_root) / test_inputs::templates_folder;
      auto verbatim = boost::filesystem::path(test_inputs::input_root) / test_inputs::verbatim_folder;
      auto v = list_files_in({templates / "passed", templates / "failed", verbatim / "passed", verbatim / "failed"});

      SECTION("File without extensions of compressed files")
      {
          for (auto &path : v)
          {
              SECTION(path.string())
              {
                  CHECK(vcf::get_compression_from_extension(path.string()) == vcf::NO_EXT);
              }
          }
      }

      SECTION("Non-Compressed file streams")
      {
          std::vector<char> line;
          line.reserve(ebi::vcf::default_line_buffer_size);

          for (auto &path : v)
          {
              std::ifstream input{path.string()};
              ebi::util::readline(input, line);
              CHECK(vcf::get_compression_from_magic_num(line) == vcf::NO_EXT);
          }
      }
  }
}
