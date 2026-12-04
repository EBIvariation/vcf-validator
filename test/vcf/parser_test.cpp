/**
 * Copyright 2015-2017 EMBL - European Bioinformatics Institute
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

#include "parser_test_aux.hpp"

namespace ebi
{
  // Versions whose test files are under test/input_files/v<version> and test/input_files/shared.
  // See test_inputs::collect_inputs for how shared templates are expanded for each version.
  const std::vector<std::string> all_versions = {"4.1", "4.2", "4.3", "4.4", "4.5"};
  const std::vector<std::string> versions_from_v43 = {"4.3", "4.4", "4.5"};

  TEST_CASE("Files that fail the validation", "[failed]")
  {
      for (auto &version : all_versions)
      {
          SECTION("v" + version)
          {
              for (auto &input : test_inputs::collect_inputs(version, "failed"))
              {
                  SECTION(input.label)
                  {
                      CHECK_FALSE(is_valid_content(input.content, input.source_name, {false}));
                  }
              }
          }
      }
  }

  TEST_CASE("Files that pass the validation", "[passed]")
  {
      for (auto &version : all_versions)
      {
          SECTION("v" + version)
          {
              for (auto &input : test_inputs::collect_inputs(version, "passed"))
              {
                  SECTION(input.label)
                  {
                      CHECK(is_valid_content(input.content, input.source_name, {false}));
                  }
              }
          }
      }
  }

  TEST_CASE("Files validated verbatim, whatever the version", "[verbatim]")
  {
      // These files test the ##fileformat line itself (missing, malformed, empty file), so they are not templates:
      // they are validated once, unmodified. The validator picks the version from the file content, not the folder.
      auto folder = boost::filesystem::path(test_inputs::input_root) / test_inputs::shared_folder / "verbatim";

      SECTION("failed")
      {
          for (auto &path : test_inputs::list_files(folder / "failed"))
          {
              SECTION(path.string())
              {
                  CHECK_FALSE(is_valid(path.string()));
              }
          }
      }

      SECTION("passed")
      {
          for (auto &path : test_inputs::list_files(folder / "passed"))
          {
              SECTION(path.string())
              {
                  CHECK(is_valid(path.string()));
              }
          }
      }
  }

  TEST_CASE("Compressed files that throw std::invalid_argument", "[compressed]")
  {
      for (auto &version : versions_from_v43)
      {
          SECTION("v" + version)
          {
              auto folder = boost::filesystem::path(test_inputs::input_root) / ("v" + version)
                            / "compressed_files/non_readable";
              for (auto &path : test_inputs::list_files(folder))
              {
                  SECTION(path.string())
                  {
                      CHECK_THROWS_AS(is_valid(path.string()), std::invalid_argument);
                  }
              }
          }
      }
  }

  TEST_CASE("Compressed files that do not throw std::invalid_argument", "[compressed]")
  {
      for (auto &version : versions_from_v43)
      {
          SECTION("v" + version)
          {
              auto folder = boost::filesystem::path(test_inputs::input_root) / ("v" + version)
                            / "compressed_files/readable";
              auto paths = test_inputs::list_files(folder / "passed");
              auto failed = test_inputs::list_files(folder / "failed");
              paths.insert(paths.end(), failed.begin(), failed.end());

              for (auto &path : paths)
              {
                  SECTION(path.string())
                  {
                      CHECK_NOTHROW(is_valid(path.string()));
                  }
              }
          }
      }
  }

  TEST_CASE("Files to validate evidence flag", "[evidence]")
  {
      for (auto &version : versions_from_v43)
      {
          SECTION("v" + version)
          {
              SECTION("Without genotypes or frequencies")
              {
                  for (auto &input : test_inputs::collect_inputs(version, "evidence/failed"))
                  {
                      SECTION(input.label + " Validate evidence")
                      {
                          CHECK_FALSE(is_valid_content(input.content, input.source_name, {true}));
                      }
                      SECTION(input.label + " Don't validate evidence")
                      {
                          CHECK(is_valid_content(input.content, input.source_name, {false}));
                      }
                  }
              }

              SECTION("With genotypes or frequencies")
              {
                  for (auto &input : test_inputs::collect_inputs(version, "evidence/passed"))
                  {
                      SECTION(input.label + " Validate evidence")
                      {
                          CHECK(is_valid_content(input.content, input.source_name, {true}));
                      }
                      SECTION(input.label + " Don't validate evidence")
                      {
                          CHECK(is_valid_content(input.content, input.source_name, {false}));
                      }
                  }
              }
          }
      }
  }
}
