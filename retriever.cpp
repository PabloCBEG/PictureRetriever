// PictureRetriever
// Copies every image and video found in a directory tree into a single
// folder ("todas_las_imagenes") created inside the chosen destination.
//
// Files that share a name and a size are treated as duplicates and copied
// once. Files that share a name but differ in size are all kept: the first
// one keeps its name and the rest get a "_repeated_name_<n>" suffix.
//
// Build: g++ -std=c++17 -O2 retriever.cpp -o retriever.exe

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;

namespace {

const char* const kOutputFolderName = "todas_las_imagenes";

// Native string type of a path: std::wstring on Windows, std::string elsewhere.
// Working on it directly avoids lossy (and possibly throwing) conversions of
// non-ASCII file names on Windows.
using NativeString = fs::path::string_type;

// ASCII-only lower-casing, enough for extensions and for the case-insensitive
// name collisions of Windows file systems.
NativeString toLower(NativeString s)
{
  for (auto& c : s)
    if (c >= 'A' && c <= 'Z')
      c = static_cast<NativeString::value_type>(c - 'A' + 'a');
  return s;
}

// Lower-case extensions of the image and video files to collect.
const std::unordered_set<NativeString>& mediaExtensions()
{
  static const std::unordered_set<NativeString> extensions = [] {
    std::unordered_set<NativeString> set;
    for (const char* ext : {".jpg", ".jpeg", ".jfif", ".png", ".tiff", ".svg", ".gif",
                            ".mp4", ".mkv", ".avi", ".mov", ".m4p", ".m4v"})
      set.insert(fs::path(ext).native());
    return set;
  }();
  return extensions;
}

bool isMediaFile(const fs::path& file)
{
  return mediaExtensions().count(toLower(file.extension().native())) != 0;
}

// Reads one line and strips surrounding blanks and the quotes Windows adds
// when a path is pasted with "Copy as path".
std::string askPath(const char* prompt)
{
  std::cout << prompt;
  std::string line;
  std::getline(std::cin, line);

  const auto first = line.find_first_not_of(" \t\r\n");
  if (first == std::string::npos)
    return "";
  line = line.substr(first, line.find_last_not_of(" \t\r\n") - first + 1);
  if (line.size() >= 2 && line.front() == '"' && line.back() == '"')
    line = line.substr(1, line.size() - 2);
  return line;
}

bool isDirectory(const fs::path& p)
{
  std::error_code ec;
  return fs::is_directory(p, ec);
}

struct CopyJob
{
  fs::path source;
  fs::path targetName;  // file name inside the output folder
};

// Asks for the source and destination directories and creates the output
// folder. Returns false, after printing the reason, if anything is invalid.
bool createfolder(fs::path& targetdirectory, fs::path& outputdirectory)
{
  const std::string target = askPath("Introduzca la ruta completa del directorio donde quiere realizar la busqueda: ");
  const std::string destination = askPath("Introduzca la ruta completa del directorio donde quiere almacenar las imagenes: ");

  targetdirectory = target;
  if (target.empty() || !isDirectory(targetdirectory))
  {
    std::cerr << "Error: el directorio de busqueda no existe o no es un directorio: " << target << std::endl;
    return false;
  }

  const fs::path destinationdirectory = destination;
  if (destination.empty() || !isDirectory(destinationdirectory))
  {
    std::cerr << "Error: el directorio de destino no existe o no es un directorio: " << destination << std::endl;
    return false;
  }

  outputdirectory = destinationdirectory / kOutputFolderName;
  std::error_code ec;
  fs::create_directory(outputdirectory, ec);  // an already existing folder is fine
  if (ec || !isDirectory(outputdirectory))
  {
    std::cerr << "Error al crear el directorio: " << (ec ? ec.message() : "ya existe un archivo con ese nombre") << std::endl;
    return false;
  }
  if (fs::equivalent(targetdirectory, outputdirectory, ec))
  {
    std::cerr << "Error: el directorio de busqueda no puede ser la propia carpeta " << kOutputFolderName << std::endl;
    return false;
  }
  return true;
}

// Walks the target tree and returns every media file found, in discovery
// order. Folders that cannot be read are skipped instead of aborting the
// whole run, and the output folder is never entered (it would make a second
// run copy its own output again).
std::vector<fs::path> iteratefolder(const fs::path& targetdirectory, const fs::path& outputdirectory)
{
  std::vector<fs::path> files;
  std::error_code ec;
  fs::recursive_directory_iterator it(targetdirectory, fs::directory_options::skip_permission_denied, ec);
  if (ec)
  {
    std::cerr << "Error: no se puede leer el directorio de busqueda: " << ec.message() << std::endl;
    return files;
  }

  const fs::recursive_directory_iterator end;
  while (it != end)
  {
    const fs::directory_entry& entry = *it;
    std::error_code statusError;
    if (entry.is_directory(statusError))
    {
      if (fs::equivalent(entry.path(), outputdirectory, statusError))
        it.disable_recursion_pending();
    }
    else if (entry.is_regular_file(statusError) && isMediaFile(entry.path()))
    {
      files.push_back(entry.path());
    }

    it.increment(ec);
    if (ec)
    {
      // A folder could not be opened: report it, skip it and carry on.
      // If moving on fails too, stop the search with what was found so far.
      std::cerr << "Aviso: " << ec.message() << std::endl;
      ec.clear();
      if (it == end)
        break;
      it.disable_recursion_pending();
      it.increment(ec);
      if (ec)
      {
        std::cerr << "Aviso: busqueda interrumpida: " << ec.message() << std::endl;
        break;
      }
    }
  }
  return files;
}

// Removes duplicates (same file name and same size) and gives every remaining
// file a unique name inside the output folder. Runs in linear time.
// Names are compared without case when checking for collisions, because the
// Windows file system would otherwise overwrite "IMG.JPG" with "img.jpg".
std::vector<CopyJob> filterlist(const std::vector<fs::path>& files, std::size_t& duplicates)
{
  // Every original name is reserved, so a generated name never takes the
  // name of a real file found later.
  std::unordered_set<NativeString> reserved;
  reserved.reserve(files.size());
  for (const fs::path& file : files)
    reserved.insert(toLower(file.filename().native()));

  std::unordered_map<NativeString, std::unordered_set<std::uintmax_t>> sizesByName;
  std::unordered_set<NativeString> assigned;  // lower-case names already used
  std::vector<CopyJob> jobs;
  jobs.reserve(files.size());
  duplicates = 0;

  for (const fs::path& file : files)
  {
    std::error_code ec;
    const std::uintmax_t size = fs::file_size(file, ec);
    const fs::path name = file.filename();

    // An unreadable size is never treated as a duplicate: the copy step will
    // report the real problem.
    auto& sizes = sizesByName[name.native()];
    if (!ec && !sizes.insert(size).second)
    {
      ++duplicates;
      continue;
    }

    fs::path targetName = name;
    if (assigned.count(toLower(name.native())) != 0)
    {
      const fs::path stem = name.stem();
      const fs::path extension = name.extension();
      for (unsigned long n = 1;; ++n)
      {
        targetName = stem;
        targetName += "_repeated_name_" + std::to_string(n);
        targetName += extension;
        const NativeString key = toLower(targetName.native());
        if (reserved.count(key) == 0 && assigned.count(key) == 0)
          break;
      }
    }
    assigned.insert(toLower(targetName.native()));
    jobs.push_back({file, std::move(targetName)});
  }
  return jobs;
}

// Copies every job into the output folder. Returns the number of files copied.
std::size_t seekforimages(const fs::path& outputdirectory, const std::vector<CopyJob>& jobs)
{
  std::size_t copied = 0;
  for (const CopyJob& job : jobs)
  {
    try
    {
      fs::copy_file(job.source, outputdirectory / job.targetName, fs::copy_options::overwrite_existing);
      ++copied;
    }
    catch (const fs::filesystem_error& e)
    {
      std::cout << "Error: " << e.what() << std::endl;
    }
  }
  return copied;
}

}  // namespace

int main()
{
  fs::path targetdirectory;
  fs::path outputdirectory;
  if (!createfolder(targetdirectory, outputdirectory))
    return 1;

  std::cout << "Hold on while we work this out for you. You can keep working on something else..." << std::endl;

  const std::vector<fs::path> files = iteratefolder(targetdirectory, outputdirectory);
  std::size_t duplicates = 0;
  const std::vector<CopyJob> jobs = filterlist(files, duplicates);
  const std::size_t copied = seekforimages(outputdirectory, jobs);

  std::cout << copied << " archivos copiados, " << duplicates << " duplicados omitidos, "
            << (jobs.size() - copied) << " errores." << std::endl;
  std::cout << "Done working. Thanks for waiting" << std::endl;
  return copied == jobs.size() ? 0 : 1;
}
