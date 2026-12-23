/** @file cli.cc
 * @brief Manage the experimental media format.
 */
#include <filesystem>
#include <iostream>

#include <CLI/CLI.hpp>

#include "media.h"

/** @brief Initialize explicitly selected removable media. */
int main(int argc, char** argv) {
  CLI::App app{"git-offline single-branch prototype"};
  argv = app.ensure_utf8(argv);
  app.require_subcommand(1);
  auto media = app.add_subcommand("media", "Manage offline media");
  media->require_subcommand(1);
  auto init = media->add_subcommand("init", "Initialize an existing directory");
  std::string path;
  init->add_option("path", path)->required();
  CLI11_PARSE(app, argc, argv);
  try {
    git_offline::Initialize(std::filesystem::u8path(path));
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
  return 0;
}
