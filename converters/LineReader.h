/**
 * \file LineReader.h
 * \brief Reading of plain or gzip-compressed text files, and small text helpers
 *
 * The same code is used for "file.f14" and "file.f14.gz": the compression is
 * recognized by the first bytes of the file. Link programs with -lz.
 */

#ifndef McConv_LineReader_h
#define McConv_LineReader_h

// C++ headers
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

// zlib
#include <zlib.h>

namespace mcconv {

//_________________
/// Reads the bytes of a plain or gzip-compressed file.
///
/// The simple zlib functions gzopen() and gzgets() are not used here: in zlib
/// 1.3.2 they report some good files as truncated and can miss files that are
/// really truncated. This class works in the same way with all zlib versions
class InputFile {
 public:
  explicit InputFile(const std::string& fileName)
    : fFile(std::fopen(fileName.c_str(), "rb")), fInput(1 << 17) {
    if (!fFile) throw std::runtime_error("cannot open file " + fileName);
    fillInput();
    // Every gzip file starts with these two bytes
    fCompressed = fStream.avail_in >= 2 && fInput[0] == 0x1f && fInput[1] == 0x8b;
    // 15: largest window (always works), +16: gzip format
    if (fCompressed && inflateInit2(&fStream, 15 + 16) != Z_OK) {
      std::fclose(fFile);
      throw std::runtime_error("cannot initialize zlib");
    }
    fInsideMember = fCompressed;
  }
  ~InputFile() {
    if (fCompressed) inflateEnd(&fStream);
    std::fclose(fFile);
  }

  // The file handle must not be copied
  InputFile(const InputFile&) = delete;
  InputFile& operator=(const InputFile&) = delete;

  /// Read up to "size" bytes (decompressed). Returns the number of bytes, 0 at
  /// the end of the file. Throws an exception if the file is damaged
  std::size_t read(char* output, std::size_t size) {
    return fCompressed ? readCompressed(output, size) : readPlain(output, size);
  }

 private:
  /// Read the next part of the file into the input buffer
  void fillInput() {
    fStream.next_in = fInput.data();
    fStream.avail_in = static_cast<uInt>(std::fread(fInput.data(), 1, fInput.size(), fFile));
    if (std::ferror(fFile)) throw std::runtime_error("read error");
  }

  std::size_t readPlain(char* output, std::size_t size) {
    if (fStream.avail_in == 0) fillInput();
    const std::size_t n = std::min<std::size_t>(size, fStream.avail_in);
    std::memcpy(output, fStream.next_in, n);
    fStream.next_in += n;
    fStream.avail_in -= static_cast<uInt>(n);
    return n;
  }

  std::size_t readCompressed(char* output, std::size_t size) {
    while (true) {
      if (fStream.avail_in == 0) fillInput();

      if (!fInsideMember) {
        // One gzip file may consist of several parts ("members"), for example
        // after "cat a.gz b.gz > c.gz". Anything else after the end of a
        // member is ignored, as the program gzip does
        if (fStream.avail_in == 0 || *fStream.next_in != 0x1f) return 0;
        inflateReset(&fStream);
        fInsideMember = true;
      }

      fStream.next_out = reinterpret_cast<Bytef*>(output);
      fStream.avail_out = static_cast<uInt>(size);
      const bool endOfFile = (fStream.avail_in == 0);
      const int code = inflate(&fStream, Z_NO_FLUSH);
      const std::size_t n = size - fStream.avail_out;

      if (code == Z_STREAM_END) {
        fInsideMember = false;   // complete, and its checksum is correct
      } else if (code != Z_OK && code != Z_BUF_ERROR) {
        throw std::runtime_error(std::string("corrupt gzip file: ") +
                                 (fStream.msg ? fStream.msg : "unknown error"));
      } else if (n == 0 && endOfFile) {
        throw std::runtime_error("truncated gzip file: unexpected end of file");
      }
      if (n > 0) return n;
    }
  }

  std::FILE* fFile;
  std::vector<unsigned char> fInput;  ///< bytes of the file, not yet processed
  z_stream fStream = {};              ///< state of zlib, position in fInput
  bool fCompressed = false;
  bool fInsideMember = false;         ///< the current gzip member is not finished
};

//_________________
/// Reads a text file line by line and keeps track of the line number
class LineReader {
 public:
  explicit LineReader(const std::string& fileName)
    : fName(fileName), fFile(fileName), fBuffer(1 << 17) {}

  /// Read the next line (without the end-of-line characters).
  /// Returns false at the end of the file
  bool next(std::string& line) {
    if (fHavePushedBack) {  // the line given back by unread()
      line = fLast;
      fHavePushedBack = false;
      ++fNumber;
      return true;
    }
    line.clear();
    fComplete = false;
    // A line may continue in the next part of the file
    while (!fComplete && (fPosition < fEnd || fillBuffer())) {
      const char* start = fBuffer.data() + fPosition;
      const char* newLine =
        static_cast<const char*>(std::memchr(start, '\n', fEnd - fPosition));
      const std::size_t length = newLine ? static_cast<std::size_t>(newLine - start)
                                         : fEnd - fPosition;
      line.append(start, length);
      fPosition += length;
      if (newLine) {
        ++fPosition;  // skip the end-of-line character
        fComplete = true;
      }
    }
    if (line.empty() && !fComplete) return false;
    while (!line.empty() && line.back() == '\r') line.pop_back();  // Windows files
    fLast = line;
    ++fNumber;
    return true;
  }

  /// Give the last line back: the next call of next() returns it again
  void unread() {
    fHavePushedBack = true;
    --fNumber;
  }

  /// False if the last line had no end-of-line character (file was cut)
  bool lineComplete() const { return fComplete; }

  /// Throw an error that shows the file name and the line number
  [[noreturn]] void fail(const std::string& message) const {
    throw std::runtime_error(fName + ":" + std::to_string(fNumber) + ": " + message);
  }

 private:
  /// Read the next part of the file. Returns false at the end of the file
  bool fillBuffer() {
    fPosition = 0;
    fEnd = 0;
    try {
      fEnd = fFile.read(fBuffer.data(), fBuffer.size());
    } catch (const std::runtime_error& error) {
      ++fNumber;
      fail(error.what());  // add the file name and the line number
    }
    return fEnd > 0;
  }

  std::string fName;
  InputFile fFile;
  std::vector<char> fBuffer;   ///< text that is not yet split into lines
  std::size_t fPosition = 0;   ///< first unused byte in fBuffer
  std::size_t fEnd = 0;        ///< number of bytes in fBuffer
  std::string fLast;
  long fNumber = 0;
  bool fHavePushedBack = false;
  bool fComplete = false;
};

//_________________
/// Split a line into words. The spaces in "line" are replaced by '\0' and the
/// returned pointers point into "line" (no copies: this is fast)
inline void splitWords(std::string& line, std::vector<const char*>& words) {
  words.clear();
  bool inWord = false;
  for (char& c : line) {
    if (c == ' ' || c == '\t') {
      c = '\0';
      inWord = false;
    } else if (!inWord) {
      words.push_back(&c);
      inWord = true;
    }
  }
}

//_________________
/// Convert the whole word to an integer. Returns false if it is not a number
inline bool parseInt(const char* word, long& value) {
  char* end = nullptr;
  errno = 0;
  value = std::strtol(word, &end, 10);
  return end != word && *end == '\0' && errno == 0;
}

//_________________
/// Convert the whole word to a floating point number. Understands the Fortran
/// forms "0.1D+01" and "0.1234-100" (three-digit exponent without "E")
inline bool parseDouble(const char* word, double& value) {
  char* end = nullptr;
  value = std::strtod(word, &end);
  if (end != word && *end == '\0') return true;

  std::string fixed(word);
  for (std::size_t i = 1; i < fixed.size(); ++i) {
    if (fixed[i] == 'D' || fixed[i] == 'd') {
      fixed[i] = 'E';
    } else if ((fixed[i] == '+' || fixed[i] == '-') &&
               (fixed[i - 1] == '.' || (fixed[i - 1] >= '0' && fixed[i - 1] <= '9'))) {
      fixed.insert(i, 1, 'E');
      break;
    }
  }
  value = std::strtod(fixed.c_str(), &end);
  return end != fixed.c_str() && *end == '\0';
}

//_________________
/// Copy a fixed-width column (Fortran format) without the surrounding spaces.
/// Returns false if the column is outside of the line or is too wide
inline bool getColumn(const std::string& line, std::size_t start, std::size_t width,
                      char (&word)[64]) {
  if (start + width > line.size() || width >= sizeof(word)) return false;
  std::size_t first = start;
  std::size_t last = start + width;
  while (first < last && line[first] == ' ') ++first;
  while (last > first && line[last - 1] == ' ') --last;
  std::memcpy(word, line.data() + first, last - first);
  word[last - first] = '\0';
  return last > first;
}

}  // namespace mcconv

#endif  // McConv_LineReader_h
