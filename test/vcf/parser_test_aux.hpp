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

#ifndef EBI_PARSER_TEST_AUX_HPP
#define EBI_PARSER_TEST_AUX_HPP

#include <algorithm>
#include <iostream>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem.hpp>

#include "catch/catch.hpp"

#include "util/stream_utils.hpp"
#include "vcf/file_structure.hpp"
#include "vcf/validator.hpp"

namespace ebi
{
  inline bool is_valid(std::string path, vcf::AdditionalChecks additionalChecks) {
      std::ifstream input{path};
      std::vector<std::unique_ptr<ebi::vcf::ReportWriter>> outputs;

      return vcf::is_valid_vcf_file(input, path, vcf::ValidationLevel::warning, outputs, additionalChecks);
  }

  inline bool is_valid(std::string path) {
      return is_valid(path, {false});
  }

  inline bool is_valid_content(const std::string &content,
                               const std::string &source_name,
                               vcf::AdditionalChecks additionalChecks) {
      std::istringstream input{content};
      std::vector<std::unique_ptr<ebi::vcf::ReportWriter>> outputs;

      return vcf::is_valid_vcf_file(input, source_name, vcf::ValidationLevel::warning, outputs, additionalChecks);
  }

  /**
   * Test inputs come from two places under test/input_files:
   *
   *  - shared/<category>/<name>.vcf: a template whose first line lists the versions it applies to, e.g.
   *        ##fileformat=VCFv{4.3,4.4,4.5}    or, for a single version,    ##fileformat=VCFv{4.5}
   *    For each listed version the first line is replaced with "##fileformat=VCFv<version>" and the rest of the
   *    file is used unchanged. This is where parser test files go.
   *  - v<version>/<category>/<name>.vcf: a file used as-is for that version only. There are currently no such
   *    folders (use a single-version template instead), but they are still read if they exist.
   *
   * Files that test the ##fileformat line itself can't be templates. They are in shared/verbatim/<category>, are
   * not listed by the functions below, and are validated once, unmodified (see parser_test.cpp).
   */
  namespace test_inputs
  {
    const std::string input_root = "test/input_files";
    const std::string shared_folder = "shared";
    const std::string template_prefix = "##fileformat=VCFv{";

    struct TestInput {
        std::string label;        // name used for the Catch SECTION
        std::string source_name;  // path of the file on disk
        std::string content;      // content to validate, with the version line already expanded
    };

    inline std::string read_file(const boost::filesystem::path &path) {
        std::ifstream input{path.string(), std::ios::binary};
        std::ostringstream content;
        content << input.rdbuf();
        return content.str();
    }

    inline std::string first_line(const std::string &content) {
        return content.substr(0, content.find('\n'));
    }

    inline std::vector<boost::filesystem::path> list_files(const boost::filesystem::path &folder) {
        std::vector<boost::filesystem::path> files;
        if (boost::filesystem::is_directory(folder)) {
            for (auto it = boost::filesystem::directory_iterator(folder); it != boost::filesystem::directory_iterator(); ++it) {
                if (boost::filesystem::is_regular_file(it->path())) {
                    files.push_back(it->path());
                }
            }
        }
        std::sort(files.begin(), files.end());
        return files;
    }

    /**
     * Returns the versions listed in a template first line ("##fileformat=VCFv{4.1,4.2}"), or an empty vector if
     * the line is not a template. Throws if the line starts like a template but can't be parsed, so that a typo
     * doesn't silently remove a file from the tests.
     */
    inline std::vector<std::string> parse_template_versions(const std::string &line) {
        if (line.compare(0, template_prefix.size(), template_prefix) != 0) {
            return {};
        }
        auto close = line.find('}');
        if (close == std::string::npos || close + 1 != line.size()) {
            throw std::invalid_argument("Malformed template version line: " + line);
        }
        std::vector<std::string> versions;
        std::istringstream list{line.substr(template_prefix.size(), close - template_prefix.size())};
        std::string version;
        while (std::getline(list, version, ',')) {
            if (version.empty()) {
                throw std::invalid_argument("Empty version in template version line: " + line);
            }
            versions.push_back(version);
        }
        if (versions.empty()) {
            throw std::invalid_argument("No version in template version line: " + line);
        }
        return versions;
    }

    /**
     * Replaces the template first line ("##fileformat=VCFv{...}") with "##fileformat=VCFv<version>". The rest of the
     * content is kept byte for byte.
     */
    inline std::string expand_template(const std::string &content, const std::string &version) {
        return "##fileformat=VCFv" + version + content.substr(first_line(content).size());
    }

    inline bool template_applies_to(const boost::filesystem::path &path, const std::string &version) {
        auto versions = parse_template_versions(first_line(read_file(path)));
        return std::find(versions.begin(), versions.end(), version) != versions.end();
    }

    /**
     * Paths of the files on disk used for a version and category: the version's own files plus the shared
     * templates that list the version. For tests that only look at the files, not at their expanded content.
     */
    inline std::vector<boost::filesystem::path> list_paths(const std::string &version, const std::string &category) {
        auto paths = list_files(boost::filesystem::path(input_root) / ("v" + version) / category);
        for (auto &path : list_files(boost::filesystem::path(input_root) / shared_folder / category)) {
            if (template_applies_to(path, version)) {
                paths.push_back(path);
            }
        }
        return paths;
    }

    /**
     * Inputs to validate for a version and category, with the templates already expanded. The result is cached,
     * because Catch runs the test case body once for each SECTION.
     */
    inline const std::vector<TestInput> &collect_inputs(const std::string &version, const std::string &category) {
        static std::map<std::pair<std::string, std::string>, std::vector<TestInput>> cache;
        auto key = std::make_pair(version, category);
        auto cached = cache.find(key);
        if (cached != cache.end()) {
            return cached->second;
        }

        auto version_folder = boost::filesystem::path(input_root) / ("v" + version) / category;
        std::vector<TestInput> inputs;
        for (auto &path : list_files(version_folder)) {
            inputs.push_back({path.string(), path.string(), read_file(path)});
        }

        for (auto &path : list_files(boost::filesystem::path(input_root) / shared_folder / category)) {
            auto content = read_file(path);
            auto versions = parse_template_versions(first_line(content));
            if (versions.empty()) {
                throw std::invalid_argument("File in the shared folder is not a template: " + path.string());
            }
            if (std::find(versions.begin(), versions.end(), version) == versions.end()) {
                continue;
            }
            if (boost::filesystem::exists(version_folder / path.filename())) {
                throw std::logic_error("Template " + path.string() + " lists version " + version + " but "
                                       + (version_folder / path.filename()).string() + " also exists");
            }
            auto expanded = expand_template(content, version);
            inputs.push_back({path.string() + " [v" + version + "]", path.string(), expanded});
        }

        return cache.emplace(key, std::move(inputs)).first->second;
    }
  }
}

#endif // EBI_PARSER_TEST_AUX_HPP

