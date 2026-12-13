#include "compressor.hpp"
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <queue>
#include <set>
#include <cctype>

code* front = nullptr;
code* rear = nullptr;

namespace {
bool isFolderArchive(const std::string& archivePath);
int extractDirectoryArchive(const std::string& archiveFilePath);
}

namespace ArchiveIO {

    bool writeBytes(int fd, const void* data, size_t size)
    {
        const auto* bytes =
            static_cast<const unsigned char*>(data);

        while (size > 0) {

            unsigned int chunk = static_cast<unsigned int>(
                std::min(size, static_cast<size_t>(INT_MAX))
            );

            int written = _write(fd, bytes, chunk);

            if (written <= 0)
                return false;

            bytes += written;
            size -= written;
        }

        return true;
    }

    bool readBytes(int fd, void* data, size_t size) {
        auto* bytes = static_cast<unsigned char*>(data);

        while (size > 0) {

            unsigned int chunk = static_cast<unsigned int>(
                std::min(size, static_cast<size_t>(INT_MAX))
            );

            int bytesRead = _read(fd, bytes, chunk);

            if (bytesRead <= 0)
                return false;

            bytes += bytesRead;
            size -= bytesRead;
        }

        return true;
    }
    bool writeUInt32(int fd, uint32_t value) {
        std::array<unsigned char, 4> buffer{};

        for (size_t i = 0; i < 4; i++) {
            buffer[i] = static_cast<unsigned char>(
                (value >> (i * 8)) & 0xFF
            );
        }

        return writeBytes(fd, buffer.data(), buffer.size());
    }

    bool writeUInt64(int fd, uint64_t value) {
        std::array<unsigned char, 8> buffer{};

        for (size_t i = 0; i < 8; i++) {
            buffer[i] = static_cast<unsigned char>(
                (value >> (i * 8)) & 0xFF
            );
        }

        return writeBytes(fd, buffer.data(), buffer.size());
    }

    bool readUInt32(int fd, uint32_t& value) {
        std::array<unsigned char, 4> buffer{};

        if (!readBytes(fd, buffer.data(), buffer.size()))
            return false;

        value = 0;

        for (size_t i = 0; i < 4; i++) {
            value |= static_cast<uint32_t>(buffer[i]) << (i * 8);
        }

        return true;
    }

    bool readUInt64(int fd, uint64_t& value) {
        std::array<unsigned char, 8> buffer{};

        if (!readBytes(fd, buffer.data(), buffer.size()))
            return false;

        value = 0;

        for (size_t i = 0; i < 8; i++) {
            value |= static_cast<uint64_t>(buffer[i]) << (i * 8);
        }

        return true;
    }

}

void destroyTree(Tree* root)
{
    if (root == nullptr)
        return;

    // Destroy left subtree
    destroyTree(root->f);

    // Destroy right subtree
    destroyTree(root->r);

    // Destroy current node
    delete root;
}

void destroyHuffmanTree(Node* root) {
    if (root == nullptr) {
        return;
    }
    destroyHuffmanTree(root->l);
    destroyHuffmanTree(root->r);

    delete root;
}

void destroyCodeList() {
    code* current = front;
    while (current != nullptr) {
        code* next = current->p;
        delete current;
        current = next;
    }
    front = nullptr;
    rear = nullptr;
}

bool isroot(Tree* node) {
    return node != nullptr && node -> f == nullptr && node->r == nullptr;
};


int convertBinaryToDecimal(int arr[], int len) {
    int decimal = 0;
    for (int i = 0; i < len; i++) {
        decimal = decimal * 2 + arr[i];
    }
    return decimal;
}

int convertDecimalToBinary(int arr[], int decimal, int len) {
    for (int i = len - 1; i >= 0; i--) {
        arr[i] = decimal % 2;
        decimal /= 2;    
    }
    return decimal;
}

bool isLeaf(Node* root)
{
    return root != nullptr &&
           root->l == nullptr &&
           root->r == nullptr;
}

void insertIntoMin_Heap(Min_Heap* heap, Node* node) {
    int i = heap -> size;
    heap -> array[i] = node;
    heap -> size++;

    while(i != 0 && heap -> array[(i - 1)/ 2] -> freq > heap -> array[i] -> freq) {
        swap(heap -> array[i], heap -> array[(i - 1) / 2]);
        i = (i - 1) / 2;
    }
}

Node* extractMinFromMin_Heap(Min_Heap* heap) {
    if (heap -> size <= 0) {
        return nullptr;
    }
    Node* minNode = heap -> array[0];
    heap ->array[0] = heap -> array[heap -> size - 1];
    heap -> size--;
    if (heap -> size > 0) {
        Heapify(heap,0);
    };
    return minNode;
}

void swap(Node*& a, Node*& x) {
    Node* temp = a;
    a = x;
    x = temp;
}

void Heapify(Min_Heap* x, int i) {
    int smallest = i;
    
    int left = 2 * i + 1;
    int right = 2 * i + 2;

    if (left < x -> size && x -> array[left]->freq < x -> array[smallest] -> freq) {
        smallest = left;
    }
    if (right < x -> size && x -> array[right] -> freq < x -> array[smallest] -> freq) {
        smallest = right;
    }
    if (smallest != i) {
        swap(x -> array[i], x -> array[smallest]);
        Heapify(x, smallest);
    }

}


void openFiles(const std::string& inputPath, const std::string& outputPath,int& fd1, int& fd2)
{
    fd1 = _open(inputPath.c_str(), _O_RDONLY | _O_BINARY);

    if (fd1 == -1) {
        perror("Failed to open input file");
        exit(1);
    }

    fd2 = _open(outputPath.c_str(),_O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY,_S_IREAD | _S_IWRITE);

    if (fd2 == -1) {
        perror("Failed to open output file");
        _close(fd1);
        exit(1);
    }
}

// Function to create min heap
Min_Heap* createAndBuildMin_Heap(char arr[], int freq[],
                                 int unique_size)
{
    int i;

    // Initializing heap
    Min_Heap* Heap = new Min_Heap(unique_size);

    // Initializing the array of pointers in minheap.
    // Pointers pointing to new nodes of character
    // and their frequency
    for (i = 0; i < unique_size; ++i) {
        Heap->array[i] = new Node(arr[i], freq[i]);
    }

    int n = Heap->size - 1;
    for (i = (n - 1) / 2; i >= 0; --i) {
        // Standard function for Heap creation
        Heapify(Heap, i);
    }

    return Heap;
}

bool isSizeOne(Min_Heap* x) {
    if (x -> size == 1) {
        return true;
    }
    return false;
}

Node* buildHuffmanTree(char arr[], int freq[], int unique_size)
{
    Min_Heap* heap = createAndBuildMin_Heap(arr, freq, unique_size);

    Node *l, *r, *top;

    while (!isSizeOne(heap))
    {
        l = extractMinFromMin_Heap(heap);
        r = extractMinFromMin_Heap(heap);

        top = new Node('$', l->freq + r->freq);

        top->l = l;
        top->r = r;

        insertIntoMin_Heap(heap, top);
    }

    Node* root = extractMinFromMin_Heap(heap);
    delete heap;
    return root;
}

void printCodesIntoFile(int fd2, struct Node* root,int t[], int top = 0){
    int i;
    if (root->l) {
        t[top] = 0;
        printCodesIntoFile(fd2, root->l, t, top + 1);
    }

    if (root->r) {
        t[top] = 1;
        printCodesIntoFile(fd2, root->r, t, top + 1);
    }

    if (isLeaf(root)) {
        auto data = (code*)malloc(sizeof(code));
        auto tree = (Tree*)malloc(sizeof(Tree));
        data->p = NULL;
        data->k = root->character;
        tree->g = root->character;
        write(fd2, &tree->g, sizeof(char));
        for (i = 0; i < top; i++) {
            data->code_arr[i] = t[i];
        }
        tree->len = top;
        write(fd2, &tree->len, sizeof(int));
        tree->dec = convertBinaryToDecimal(data->code_arr, top);
        write(fd2, &tree->dec, sizeof(int));
        data->l = top;
        data->p = NULL; 
        std::cout << "Writing character: "
        << root->character
        << " | Code length: "
        << top << '\n';
        if (front == nullptr) {
            front = rear = data;
        }
        else {
            rear->p = data;
            rear = data;
        }
    }
}


// Function to compress file
void compressFile(int fd1, int fd2, unsigned char a)
{
    char n;
    int h = 0, i;

    // Codes are written into file in bit by bit format
    while (read(fd1, &n, sizeof(char)) != 0) {
        rear = front;
        while (rear->k != n && rear->p != NULL) {
            rear = rear->p;
        }
        if (rear->k == n) {
            for (i = 0; i < rear->l; i++) {
                if (h < 7) {
                    if (rear->code_arr[i] == 1) {
                        a++;
                        a = a << 1;
                        h++;
                    }
                    else if (rear->code_arr[i] == 0) {
                        a = a << 1;
                        h++;
                    }
                }
                else if (h == 7) {
                    if (rear->code_arr[i] == 1) {
                        a++;
                        h = 0;
                    }
                    else {
                        h = 0;
                    }
                    write(fd2, &a, sizeof(char));
                    a = 0;
                }
            }
        }
    }
    for (i = 0; i < 7 - h; i++) {
        a = a << 1;
    }
    write(fd2, &a, sizeof(char));
}

Tree* ReBuildHuffmanTree(int fd1, int size)
{
    if (size <= 0 || size > 256)
        return nullptr;

    // Create root
    Tree* root = new Tree{};

    for (int k = 0; k < size; k++)
    {
        // Read metadata
        Tree record{};

        if (!ExtractCodesFromFile(fd1, record))
        {
            destroyTree(root);
            return nullptr;
        }

        // Validate metadata
        if (record.len <= 0 ||
            record.len > 31 ||
            record.dec < 0)
        {
            destroyTree(root);
            return nullptr;
        }

        // Convert decimal code into binary
        int bin[MAX]{};

        convertDecimalToBinary(
            bin,
            record.dec,
            record.len
        );

        // Start at root
        Tree* current = root;

        // Reconstruct path
        for (int j = 0; j < record.len; j++)
        {
            if (bin[j] == 0)
            {
                if (current->f == nullptr)
                    current->f = new Tree{};

                current = current->f;
            }
            else
            {
                if (current->r == nullptr)
                    current->r = new Tree{};

                current = current->r;
            }
        }

        // Store character at leaf
        current->g = record.g;
        current->len = record.len;
        current->dec = record.dec;
    }

    return root;
}

bool decompressFile(int fd1, int fd2, int f, Tree* root)
{
    int k = 0;
    unsigned char p;

    if (f <= 0)
        return false;

    // Check whether the Huffman tree exists
    if (root == nullptr)
    {
        std::cerr << "Huffman tree is missing" << std::endl;
        return false;
    }

    // Start traversal from the reconstructed root
    Tree* tree_temp = root;

    // Handle a file containing only one unique character
    if (isroot(root))
    {
        for (int i = 0; i < f; i++)
        {
            if (_write(fd2, &root->g, 1) != 1)
            {
                perror("Failed to write decompressed data");
                return false;
            }
        }

        return false;
    }

    while (k < f)
    {
        int bytesRead = _read(fd1, &p, 1);

        if (bytesRead != 1) {
            std::cerr << "Failed to read compressed data\n";
            return false;
        }

        // Process each bit, starting from the MSB
        for (int i = 7; i >= 0; i--) {
            int bit = (p >> i) & 1;

            if (bit == 0)
                tree_temp = tree_temp->f;
            else
                tree_temp = tree_temp->r;

            if (tree_temp == nullptr) {
                std::cerr << "Invalid Huffman bitstream\n";
                return false;
            }

            // Check whether we reached a leaf  
            if (isroot(tree_temp)) {
                if (_write(fd2, &tree_temp->g, 1) != 1) {
                    perror("Failed to write decompressed data");
                    return true;
                }

                k++;

                // Start decoding the next character
                tree_temp = root;

                if (k == f)
                    break;
            }
        }
    }
    return true;
}

bool ExtractCodesFromFile(int fd1, Tree& record)
{
    // Read the character
    if (_read(fd1, &record.g, sizeof(char)) != sizeof(char))
        return false;

    // Read the Huffman code length
    if (_read(fd1, &record.len, sizeof(int)) != sizeof(int))
        return false;

    // Read the decimal representation
    if (_read(fd1, &record.dec, sizeof(int)) != sizeof(int))
        return false;

    return true;
}

int compressFileFromPath(const std::string& inputPath) {
    int fd1 = _open(inputPath.c_str(), O_RDONLY | O_BINARY);
    if (fd1 == -1) {
        perror("Failed to open input File");
        return 1;
    }
    int frequencies[MAX]{};
    int original_size = 0;
    unsigned char ch;
    int bytesRead;
    while ((bytesRead = _read(fd1, &ch, 1)) == 1) {
        frequencies[ch]++;
        original_size++;
    }
    if (bytesRead == -1) {
        perror("Failed to read InputFile");
        _close(fd1);
        return 1;
    }
    char arr [MAX];
    int freq[MAX];

    int unique_size = 0;

        for (int i = 0; i < MAX; i++) {
            if (frequencies[i] > 0) {
                arr[unique_size] = static_cast<char>(i);
                freq[unique_size] = frequencies[i];

                unique_size++;
            }
        }
            std::cout << "Original size: " << original_size << '\n';
            std::cout << "Unique characters: " << unique_size << '\n';
        if (unique_size < 2) {
            std::cerr << "Need at least two unique characters.\n";
            _close(fd1);
            return 1;
        }
        Node* root = buildHuffmanTree(arr, freq, unique_size);
        if (root == nullptr) {
            std::cerr << "Failed to build Huffman tree." << std::endl;
            _close(fd1);
            return 1;
        }
        std::string outputPath = inputPath + ".huff";
        int fd2 = _open(outputPath.c_str(), _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY, _S_IREAD | _S_IWRITE);
        if (fd2 == -1) {
            perror("failed to create Compressed File");
            destroyHuffmanTree(root);
            _close(fd1);
            return 1;
        } 
        if (_write(fd2, &original_size, sizeof(int)) != sizeof(int) || _write(fd2, &unique_size, sizeof(int)) != sizeof(int)) {
            perror("Failed to write File header");
            _close(fd1);
            _close(fd2);
            destroyHuffmanTree(root);
            return 1;
        }
        std::cout << "Header written!\n";
        std::cout << "Current output position: " << _tell(fd2) << '\n';
        int t[MAX]{};
        front = nullptr;
        rear = nullptr;
        printCodesIntoFile(fd2, root, t, 0);
        if (_lseek(fd1, 0, SEEK_SET) == -1) {
            perror("Failed to reset input File");
            _close(fd1);
            _close(fd2);
            destroyHuffmanTree(root);
            return 1;
        }
        compressFile(fd1, fd2, 0);
        _close(fd1);
        _close(fd2);
        destroyHuffmanTree(root);
        std::cout << "Compression completed" << std::endl;
        std::cout << "Output" << outputPath << std::endl;
        return 0;
    }

std::optional<std::filesystem::path> chooseExtractionPath(const std::filesystem::path& suggestedPath) {
    std::array<wchar_t, 32768> fileBuffer{};

    std::wstring filename = suggestedPath.filename().wstring();

    if (filename.size() >= fileBuffer.size()) {
        std::cerr << "Filename is too long." << std::endl;
        return std::nullopt;
    }

    std::copy(filename.begin(), filename.end(), fileBuffer.begin());

    std::wstring initialDirectory = suggestedPath.parent_path().wstring();

    std::wstring defaultExtension = suggestedPath.extension().wstring();

    if (!defaultExtension.empty() && defaultExtension.front() == L'.') {
        defaultExtension.erase(0, 1);
    }

    static constexpr wchar_t filter[] =
        L"All files (*.*)\0*.*\0\0";

    OPENFILENAMEW ofn{};

    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = fileBuffer.data();
    ofn.nMaxFile = static_cast<DWORD>(fileBuffer.size());

    ofn.lpstrInitialDir = initialDirectory.empty()
        ? nullptr
        : initialDirectory.c_str();

    ofn.lpstrTitle = L"Choose extracted filename";

    ofn.lpstrDefExt = defaultExtension.empty()
        ? nullptr
        : defaultExtension.c_str();

    ofn.Flags =
        OFN_EXPLORER |
        OFN_PATHMUSTEXIST |
        OFN_NOCHANGEDIR |
        OFN_HIDEREADONLY;

    if (!GetSaveFileNameW(&ofn)) {

        DWORD error = CommDlgExtendedError();

        if (error != 0) {
            std::cerr << "Save dialog error: " << error << std::endl;
        }

        return std::nullopt;
    }

    return std::filesystem::path(fileBuffer.data());
}

int extractFileFromPath(const std::string& archivepath) {
    std::filesystem::path inputPath = archivepath;
    if (inputPath.extension() != ".huff") {
        std::cerr << "Invalid archive extension. Expected .huff" << std::endl;
        return 1;
    }
    if (isFolderArchive(archivepath))
        return extractDirectoryArchive(archivepath);

    int fd1 = _open(archivepath.c_str(), O_RDONLY | O_BINARY);
    if (fd1 == -1) {
        perror("failed to open compressed archive");
        return 1;
    }
    int original_size{};
    int unique_size{};

    if (_read(fd1, &original_size, sizeof(int)) != sizeof(int)) {
        std::cerr << "Failed to read orginal file size" << std::endl;
        _close(fd1);
        return 1;
    }
    if (_read(fd1, &unique_size, sizeof(int)) != sizeof(int)) {
        std::cerr << "Failed to read unique character count" << std::endl;
        _close(fd1);
        return 1;
    }

    std::cout << "Original size: " << original_size << '\n';
    std::cout << "Unique size: " << unique_size << '\n';
    if (original_size <= 0 || unique_size < 2 || unique_size > MAX) {
        std::cerr << "Invalid or unsupported archive" << std::endl;
        _close(fd1);
        return 1;
    }
    Tree* root = ReBuildHuffmanTree(fd1, unique_size);
    if (root == nullptr) {
        std::cerr << "Failed to reconstruct Huffman tree" << std::endl;
        _close(fd1);
        return 1;
    }

    std::filesystem::path outputPath = inputPath;
    outputPath.replace_extension();

    int fd2 = -1;

    while (fd2 == -1) {

        std::error_code error;

        bool exists = std::filesystem::exists(outputPath, error);

        if (error) {
            std::cerr << "Failed to check output path: "
                    << error.message() << std::endl;

            destroyTree(root);
            _close(fd1);
            return 1;
        }

        if (exists) {

            std::wcout << L"File already exists: "
                    << outputPath.wstring() << std::endl;

            auto selectedPath = chooseExtractionPath(outputPath);

            if (!selectedPath) {
                std::cout << "Extraction cancelled." << std::endl;

                destroyTree(root);
                _close(fd1);
                return 1;
            }

            outputPath = *selectedPath;
            continue;
        }
        fd2 = _wopen(
            outputPath.c_str(),
            _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY,
            _S_IREAD | _S_IWRITE
        );
        if (fd2 == -1 && errno != EEXIST) {
            perror("Failed to create output file");

            destroyTree(root);
            _close(fd1);
            return 1;
        }
    }
    bool success = decompressFile(fd1, fd2, original_size, root);
    _close(fd1); 
    _close(fd2);

    destroyTree(root);
    if (!success) {
        std::cerr << "Extraction failed" << std::endl;
        std::error_code error;
        std::filesystem::remove(outputPath, error);
        return 1;
    }
    std::cout << "Extraction Completed" << std::endl;
    std::cout << "Ouput: " << outputPath.string() << std::endl;
    return 0;
}

std::optional<std::vector<ArchiveEntry>> collectDirectoryEntries(const std::filesystem::path& folderPath, std::string& errorMessage)
{
    namespace fs = std::filesystem;

    errorMessage.clear();

    std::error_code ec;

    fs::path root = fs::absolute(folderPath, ec).lexically_normal();

    if (ec) {
        errorMessage = "Failed to resolve directory path: " + ec.message();
        return std::nullopt;
    }

    fs::file_status rootStatus = fs::symlink_status(root, ec);

    if (ec || !fs::is_directory(rootStatus) || fs::is_symlink(rootStatus)) {
        errorMessage = "Invalid directory path.";
        return std::nullopt;
    }

    std::vector<ArchiveEntry> entries;

    fs::recursive_directory_iterator it(root, ec);
    fs::recursive_directory_iterator end;

    if (ec) {
        errorMessage = "Failed to open directory: " + ec.message();
        return std::nullopt;
    }

    while (it != end) {

        fs::path currentPath = it->path();

        fs::file_status status = it->symlink_status(ec);

        if (ec) {
            errorMessage = "Failed to inspect: " +
                currentPath.string() + ": " + ec.message();

            return std::nullopt;
        }

        if (fs::is_symlink(status)) {
            errorMessage = "Symbolic links are not supported yet: " +
                currentPath.string();

            return std::nullopt;
        }

        bool isDirectory = fs::is_directory(status);
        bool isFile = fs::is_regular_file(status);

        if (!isDirectory && !isFile) {
            errorMessage = "Unsupported filesystem entry: " +
                currentPath.string();

            return std::nullopt;
        }

        fs::path relativePath = currentPath.lexically_relative(root);

        if (relativePath.empty()) {
            errorMessage = "Failed to generate relative path.";
            return std::nullopt;
        }

        entries.push_back({
            relativePath,
            isDirectory
        });

        it.increment(ec);

        if (ec) {
            errorMessage = "Directory traversal failed: " + ec.message();
            return std::nullopt;
        }
    }

    std::sort(
        entries.begin(),
        entries.end(),
        [](const ArchiveEntry& a, const ArchiveEntry& b) {
            return a.relativePath < b.relativePath;
        }
    );

    return entries;
}

namespace {

struct FolderHuffmanNode {
    uint64_t frequency;
    int symbol;
    int minimumSymbol;
    FolderHuffmanNode* left;
    FolderHuffmanNode* right;
};

struct FolderHuffmanNodeOrder {
    bool operator()(const FolderHuffmanNode* left, const FolderHuffmanNode* right) const
    {
        if (left->frequency != right->frequency)
            return left->frequency > right->frequency;
        return left->minimumSymbol > right->minimumSymbol;
    }
};

using FolderHuffmanCodes = std::array<std::vector<unsigned char>, MAX>;

bool writeUInt16(std::ostream& output, uint16_t value)
{
    for (unsigned int shift = 0; shift < 16; shift += 8)
        output.put(static_cast<char>((value >> shift) & 0xFF));
    return static_cast<bool>(output);
}

bool writeUInt32(std::ostream& output, uint32_t value)
{
    for (unsigned int shift = 0; shift < 32; shift += 8)
        output.put(static_cast<char>((value >> shift) & 0xFF));
    return static_cast<bool>(output);
}

bool writeUInt64(std::ostream& output, uint64_t value)
{
    for (unsigned int shift = 0; shift < 64; shift += 8)
        output.put(static_cast<char>((value >> shift) & 0xFF));
    return static_cast<bool>(output);
}

bool readUInt16(std::istream& input, uint16_t& value)
{
    value = 0;
    for (unsigned int shift = 0; shift < 16; shift += 8) {
        const int byte = input.get();
        if (byte == std::char_traits<char>::eof())
            return false;
        value |= static_cast<uint16_t>(static_cast<unsigned char>(byte)) << shift;
    }
    return true;
}

bool readUInt32(std::istream& input, uint32_t& value)
{
    value = 0;
    for (unsigned int shift = 0; shift < 32; shift += 8) {
        const int byte = input.get();
        if (byte == std::char_traits<char>::eof())
            return false;
        value |= static_cast<uint32_t>(static_cast<unsigned char>(byte)) << shift;
    }
    return true;
}

bool readUInt64(std::istream& input, uint64_t& value)
{
    value = 0;
    for (unsigned int shift = 0; shift < 64; shift += 8) {
        const int byte = input.get();
        if (byte == std::char_traits<char>::eof())
            return false;
        value |= static_cast<uint64_t>(static_cast<unsigned char>(byte)) << shift;
    }
    return true;
}

FolderHuffmanNode* buildFolderHuffmanTree(
    const std::array<uint64_t, MAX>& frequencies,
    std::vector<std::unique_ptr<FolderHuffmanNode>>& nodes)
{
    std::priority_queue<
        FolderHuffmanNode*,
        std::vector<FolderHuffmanNode*>,
        FolderHuffmanNodeOrder> pending;

    for (int symbol = 0; symbol < MAX; ++symbol) {
        if (frequencies[symbol] == 0)
            continue;
        nodes.push_back(std::make_unique<FolderHuffmanNode>(
            FolderHuffmanNode{frequencies[symbol], symbol, symbol, nullptr, nullptr}));
        pending.push(nodes.back().get());
    }

    while (pending.size() > 1) {
        FolderHuffmanNode* left = pending.top();
        pending.pop();
        FolderHuffmanNode* right = pending.top();
        pending.pop();
        nodes.push_back(std::make_unique<FolderHuffmanNode>(FolderHuffmanNode{
            left->frequency + right->frequency,
            -1,
            std::min(left->minimumSymbol, right->minimumSymbol),
            left,
            right
        }));
        pending.push(nodes.back().get());
    }

    return pending.empty() ? nullptr : pending.top();
}

void buildFolderHuffmanCodes(
    FolderHuffmanNode* node,
    std::vector<unsigned char>& path,
    FolderHuffmanCodes& codes)
{
    if (node->symbol >= 0) {
        codes[node->symbol] = path;
        if (codes[node->symbol].empty())
            codes[node->symbol].push_back(0);
        return;
    }

    path.push_back(0);
    buildFolderHuffmanCodes(node->left, path, codes);
    path.back() = 1;
    buildFolderHuffmanCodes(node->right, path, codes);
    path.pop_back();
}

class FolderBitWriter {
public:
    explicit FolderBitWriter(std::ostream& output)
        : output_(output)
    {
    }

    bool write(const std::vector<unsigned char>& code)
    {
        for (unsigned char bit : code) {
            byte_ = static_cast<unsigned char>((byte_ << 1) | bit);
            ++usedBits_;
            if (usedBits_ == 8) {
                output_.put(static_cast<char>(byte_));
                if (!output_)
                    return false;
                byte_ = 0;
                usedBits_ = 0;
            }
        }
        return true;
    }

    bool finish()
    {
        if (usedBits_ != 0) {
            byte_ = static_cast<unsigned char>(byte_ << (8 - usedBits_));
            output_.put(static_cast<char>(byte_));
        }
        return static_cast<bool>(output_);
    }

private:
    std::ostream& output_;
    unsigned char byte_ = 0;
    unsigned int usedBits_ = 0;
};

bool countFileBytes(
    const std::filesystem::path& path,
    std::array<uint64_t, MAX>& frequencies,
    uint64_t& originalSize)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;

    char byte;
    while (input.get(byte)) {
        const unsigned char symbol = static_cast<unsigned char>(byte);
        if (frequencies[symbol] == std::numeric_limits<uint64_t>::max() ||
            originalSize == std::numeric_limits<uint64_t>::max())
            return false;
        ++frequencies[symbol];
        ++originalSize;
    }
    return input.eof();
}

bool writeFolderFile(
    std::ostream& archive,
    const std::filesystem::path& filePath,
    std::string& errorMessage)
{
    std::array<uint64_t, MAX> frequencies{};
    uint64_t originalSize = 0;
    if (!countFileBytes(filePath, frequencies, originalSize)) {
        errorMessage = "Failed to read file: " + filePath.string();
        return false;
    }

    std::vector<std::unique_ptr<FolderHuffmanNode>> nodes;
    FolderHuffmanNode* root = buildFolderHuffmanTree(frequencies, nodes);
    FolderHuffmanCodes codes;
    if (root != nullptr) {
        std::vector<unsigned char> path;
        buildFolderHuffmanCodes(root, path, codes);
    }

    uint16_t uniqueCount = 0;
    uint64_t bitCount = 0;
    for (int symbol = 0; symbol < MAX; ++symbol) {
        if (frequencies[symbol] == 0)
            continue;
        ++uniqueCount;
        const uint64_t codeLength = static_cast<uint64_t>(codes[symbol].size());
        if (frequencies[symbol] >
            (std::numeric_limits<uint64_t>::max() - bitCount) / codeLength) {
            errorMessage = "File is too large to encode: " + filePath.string();
            return false;
        }
        bitCount += frequencies[symbol] * codeLength;
    }

    if (!writeUInt64(archive, originalSize) ||
        !writeUInt16(archive, uniqueCount)) {
        errorMessage = "Failed to write directory archive.";
        return false;
    }
    for (int symbol = 0; symbol < MAX; ++symbol) {
        if (frequencies[symbol] == 0)
            continue;
        archive.put(static_cast<char>(symbol));
        if (!writeUInt64(archive, frequencies[symbol])) {
            errorMessage = "Failed to write directory archive.";
            return false;
        }
    }
    if (!writeUInt64(archive, bitCount)) {
        errorMessage = "Failed to write directory archive.";
        return false;
    }

    std::ifstream input(filePath, std::ios::binary);
    if (!input) {
        errorMessage = "Failed to reopen file: " + filePath.string();
        return false;
    }
    FolderBitWriter bitWriter(archive);
    std::array<uint64_t, MAX> encodedFrequencies{};
    char byte;
    while (input.get(byte)) {
        const unsigned char symbol = static_cast<unsigned char>(byte);
        if (encodedFrequencies[symbol] == std::numeric_limits<uint64_t>::max()) {
            errorMessage = "File changed while being compressed: " + filePath.string();
            return false;
        }
        ++encodedFrequencies[symbol];
        if (codes[symbol].empty()) {
            errorMessage = "File changed while being compressed: " + filePath.string();
            return false;
        }
        if (!bitWriter.write(codes[symbol])) {
            errorMessage = "Failed to write compressed file data.";
            return false;
        }
    }
    if (!input.eof() || encodedFrequencies != frequencies || !bitWriter.finish()) {
        errorMessage = "Failed to read or write file data: " + filePath.string();
        return false;
    }
    return true;
}

std::string toUtf8String(const std::filesystem::path& path)
{
    const auto utf8Path = path.generic_u8string();
    std::string result;
    result.reserve(utf8Path.size());
    for (auto character : utf8Path)
        result.push_back(static_cast<char>(character));
    return result;
}

std::filesystem::path pathFromUtf8(const std::string& value)
{
#if defined(__cpp_char8_t)
    std::basic_string<char8_t> utf8Path;
    utf8Path.reserve(value.size());
    for (unsigned char character : value)
        utf8Path.push_back(static_cast<char8_t>(character));
    return std::filesystem::path(utf8Path);
#else
    return std::filesystem::u8path(value);
#endif
}

bool isSafeArchivePath(const std::string& storedPath, std::filesystem::path& relativePath)
{
    namespace fs = std::filesystem;
    if (storedPath.empty() ||
        storedPath.front() == '/' ||
        storedPath.front() == '\\' ||
        storedPath.find('\0') != std::string::npos ||
        storedPath.find(':') != std::string::npos)
        return false;

    relativePath = pathFromUtf8(storedPath);
    if (relativePath.empty() || relativePath.is_absolute() ||
        relativePath.has_root_name() || relativePath.has_root_directory())
        return false;

    for (const auto& component : relativePath) {
        if (component.empty() || component == "." || component == "..")
            return false;
        const std::string name = toUtf8String(component);
        if (name.back() == '.' || name.back() == ' ')
            return false;
        std::string deviceName = name.substr(0, name.find('.'));
        std::transform(deviceName.begin(), deviceName.end(), deviceName.begin(),
                       [](unsigned char character) {
                           return static_cast<char>(std::tolower(character));
                       });
        if (deviceName == "con" || deviceName == "prn" ||
            deviceName == "aux" || deviceName == "nul" ||
            (deviceName.size() == 4 &&
             (deviceName.compare(0, 3, "com") == 0 ||
              deviceName.compare(0, 3, "lpt") == 0) &&
             deviceName[3] >= '1' && deviceName[3] <= '9'))
            return false;
    }
    return true;
}

struct FolderExtractionCleanup {
    std::filesystem::path path;
    bool keep = false;

    ~FolderExtractionCleanup()
    {
        if (keep)
            return;
        std::error_code error;
        std::filesystem::remove_all(path, error);
        if (error)
            std::cerr << "Failed to remove incomplete extraction: "
                      << error.message() << std::endl;
    }
};

bool extractFolderFile(
    std::istream& archive,
    std::ostream& output,
    uint64_t originalSize,
    uint16_t uniqueCount)
{
    if (uniqueCount > MAX)
        return false;

    std::array<uint64_t, MAX> frequencies{};
    uint64_t frequencyTotal = 0;
    for (uint16_t i = 0; i < uniqueCount; ++i) {
        const int symbolByte = archive.get();
        uint64_t frequency = 0;
        if (symbolByte == std::char_traits<char>::eof() ||
            !readUInt64(archive, frequency) ||
            frequency == 0)
            return false;
        const unsigned char symbol = static_cast<unsigned char>(symbolByte);
        if (frequencies[symbol] != 0 ||
            frequency > std::numeric_limits<uint64_t>::max() - frequencyTotal)
            return false;
        frequencies[symbol] = frequency;
        frequencyTotal += frequency;
    }

    uint64_t bitCount = 0;
    if (!readUInt64(archive, bitCount) ||
        frequencyTotal != originalSize ||
        ((originalSize == 0) != (uniqueCount == 0)))
        return false;

    std::vector<std::unique_ptr<FolderHuffmanNode>> nodes;
    FolderHuffmanNode* root = buildFolderHuffmanTree(frequencies, nodes);
    FolderHuffmanCodes codes;
    if (root != nullptr) {
        std::vector<unsigned char> path;
        buildFolderHuffmanCodes(root, path, codes);
    }

    uint64_t expectedBits = 0;
    for (int symbol = 0; symbol < MAX; ++symbol) {
        if (frequencies[symbol] == 0)
            continue;
        const uint64_t codeLength = static_cast<uint64_t>(codes[symbol].size());
        if (frequencies[symbol] >
            (std::numeric_limits<uint64_t>::max() - expectedBits) / codeLength)
            return false;
        expectedBits += frequencies[symbol] * codeLength;
    }
    if (bitCount != expectedBits)
        return false;

    std::vector<char> outputBuffer;
    outputBuffer.reserve(65536);

    if (originalSize == 0)
        return static_cast<bool>(output);

    if (root->symbol >= 0) {
        if (bitCount != originalSize)
            return false;
        uint64_t bitsRemaining = bitCount;
        while (bitsRemaining > 0) {
            const int packedByte = archive.get();
            if (packedByte == std::char_traits<char>::eof())
                return false;
            const unsigned int validBits = static_cast<unsigned int>(
                std::min<uint64_t>(bitsRemaining, 8));
            const unsigned int paddingBits = 8 - validBits;
            const unsigned char value = static_cast<unsigned char>(packedByte);
            if ((value >> paddingBits) != 0)
                return false;
            bitsRemaining -= validBits;
        }

        outputBuffer.assign(65536, static_cast<char>(root->symbol));
        uint64_t bytesRemaining = originalSize;
        while (bytesRemaining > 0) {
            const size_t count = static_cast<size_t>(
                std::min<uint64_t>(bytesRemaining, outputBuffer.size()));
            output.write(outputBuffer.data(), static_cast<std::streamsize>(count));
            if (!output)
                return false;
            bytesRemaining -= count;
        }
        return true;
    }

    std::array<uint64_t, MAX> decodedFrequencies{};
    FolderHuffmanNode* current = root;
    uint64_t decodedSize = 0;
    unsigned char packedByte = 0;
    for (uint64_t bitIndex = 0; bitIndex < bitCount; ++bitIndex) {
        if ((bitIndex & 7) == 0) {
            const int nextByte = archive.get();
            if (nextByte == std::char_traits<char>::eof())
                return false;
            packedByte = static_cast<unsigned char>(nextByte);
        }

        const unsigned int shift = 7 - static_cast<unsigned int>(bitIndex & 7);
        const bool bit = ((packedByte >> shift) & 1) != 0;
        current = bit ? current->right : current->left;
        if (current == nullptr)
            return false;

        if (current->symbol >= 0) {
            const int symbol = current->symbol;
            if (decodedFrequencies[symbol] == frequencies[symbol] ||
                decodedSize == originalSize)
                return false;
            ++decodedFrequencies[symbol];
            ++decodedSize;
            outputBuffer.push_back(static_cast<char>(symbol));
            current = root;
            if (outputBuffer.size() == outputBuffer.capacity()) {
                output.write(outputBuffer.data(),
                             static_cast<std::streamsize>(outputBuffer.size()));
                if (!output)
                    return false;
                outputBuffer.clear();
            }
        }
    }

    if (decodedSize != originalSize || current != root ||
        decodedFrequencies != frequencies)
        return false;
    if (!outputBuffer.empty())
        output.write(outputBuffer.data(),
                     static_cast<std::streamsize>(outputBuffer.size()));
    return static_cast<bool>(output);
}

int compressDirectoryFromPath(
    const std::filesystem::path& folderPath,
    const std::vector<ArchiveEntry>& entries)
{
    namespace fs = std::filesystem;
    if (entries.size() > MAX_ARCHIVE_ENTRIES) {
        std::cerr << "Directory contains too many entries to archive." << std::endl;
        return 1;
    }

    std::error_code error;
    const fs::path root = fs::absolute(folderPath, error).lexically_normal();
    if (error) {
        std::cerr << "Failed to resolve directory path: " << error.message() << std::endl;
        return 1;
    }

    const std::string rootName = root.filename().string();
    if (rootName.empty()) {
        std::cerr << "Cannot create an archive for a filesystem root." << std::endl;
        return 1;
    }
    const fs::path archivePath = root.parent_path() / (rootName + ".huff");
    std::ofstream archive(archivePath, std::ios::binary | std::ios::trunc);
    if (!archive) {
        std::cerr << "Failed to create directory archive: "
                  << archivePath.string() << std::endl;
        return 1;
    }

    archive.write(FOLDER_ARCHIVE_MAGIC.data(),
                  static_cast<std::streamsize>(FOLDER_ARCHIVE_MAGIC.size()));
    if (!archive ||
        !writeUInt32(archive, FOLDER_ARCHIVE_VERSION) ||
        !writeUInt32(archive, static_cast<uint32_t>(entries.size()))) {
        std::cerr << "Failed to write directory archive header." << std::endl;
        return 1;
    }

    for (const auto& entry : entries) {
        const std::string storedPath = toUtf8String(entry.relativePath);
        if (storedPath.empty() || storedPath.size() > MAX_PATH_LENGTH) {
            std::cerr << "Archive path is empty or too long." << std::endl;
            return 1;
        }
        archive.put(static_cast<char>(
            entry.isDirectory ? ArchiveEntryType::Directory : ArchiveEntryType::File));
        if (!writeUInt32(archive, static_cast<uint32_t>(storedPath.size()))) {
            std::cerr << "Failed to write directory archive." << std::endl;
            return 1;
        }
        archive.write(storedPath.data(),
                      static_cast<std::streamsize>(storedPath.size()));
        if (!archive) {
            std::cerr << "Failed to write directory archive." << std::endl;
            return 1;
        }
        if (!entry.isDirectory) {
            std::string errorMessage;
            if (!writeFolderFile(archive, root / entry.relativePath, errorMessage)) {
                std::cerr << errorMessage << std::endl;
                return 1;
            }
        }
    }

    archive.flush();
    if (!archive) {
        std::cerr << "Failed to finish directory archive." << std::endl;
        return 1;
    }
    std::cout << "Directory compression completed." << std::endl;
    std::cout << "Output: " << archivePath.string() << std::endl;
    return 0;
}

int extractDirectoryArchive(const std::string& archiveFilePath)
{
    namespace fs = std::filesystem;
    std::ifstream archive(archiveFilePath, std::ios::binary);
    if (!archive) {
        std::cerr << "Failed to open directory archive." << std::endl;
        return 1;
    }

    std::array<char, FOLDER_ARCHIVE_MAGIC.size()> magic{};
    archive.read(magic.data(), static_cast<std::streamsize>(magic.size()));
    uint32_t version = 0;
    uint32_t entryCount = 0;
    if (!archive ||
        magic != FOLDER_ARCHIVE_MAGIC ||
        !readUInt32(archive, version) ||
        !readUInt32(archive, entryCount) ||
        version != FOLDER_ARCHIVE_VERSION ||
        entryCount > MAX_ARCHIVE_ENTRIES) {
        std::cerr << "Invalid or unsupported directory archive." << std::endl;
        return 1;
    }

    fs::path outputRoot = fs::path(archiveFilePath);
    outputRoot.replace_extension();
    if (outputRoot.filename().empty()) {
        std::cerr << "Cannot determine an extraction folder name." << std::endl;
        return 1;
    }

    std::error_code error;
    if (!fs::create_directory(outputRoot, error)) {
        if (error)
            std::cerr << "Failed to create extraction folder: "
                      << error.message() << std::endl;
        else
            std::cerr << "Extraction folder already exists: "
                      << outputRoot.string() << std::endl;
        return 1;
    }
    FolderExtractionCleanup cleanup{outputRoot};
    std::set<std::string> seenPaths;

    for (uint32_t i = 0; i < entryCount; ++i) {
        const int typeByte = archive.get();
        uint32_t pathLength = 0;
        if (typeByte == std::char_traits<char>::eof() ||
            !readUInt32(archive, pathLength) ||
            pathLength == 0 ||
            pathLength > MAX_PATH_LENGTH) {
            std::cerr << "Invalid directory archive entry." << std::endl;
            return 1;
        }

        std::string storedPath(pathLength, '\0');
        archive.read(&storedPath[0], static_cast<std::streamsize>(pathLength));
        fs::path relativePath;
        if (!archive ||
            !isSafeArchivePath(storedPath, relativePath) ||
            !seenPaths.insert(toUtf8String(relativePath)).second) {
            std::cerr << "Invalid or duplicate path in directory archive." << std::endl;
            return 1;
        }

        const fs::path outputPath = outputRoot / relativePath;
        const auto type = static_cast<ArchiveEntryType>(
            static_cast<unsigned char>(typeByte));
        if (type == ArchiveEntryType::Directory) {
            if (!fs::create_directories(outputPath, error) && error) {
                std::cerr << "Failed to create extracted directory: "
                          << error.message() << std::endl;
                return 1;
            }
            if (!fs::is_directory(outputPath, error) || error) {
                std::cerr << "Archive directory conflicts with another entry." << std::endl;
                return 1;
            }
            continue;
        }
        if (type != ArchiveEntryType::File) {
            std::cerr << "Invalid entry type in directory archive." << std::endl;
            return 1;
        }

        uint64_t originalSize = 0;
        uint16_t uniqueCount = 0;
        if (!readUInt64(archive, originalSize) ||
            !readUInt16(archive, uniqueCount) ||
            uniqueCount > MAX) {
            std::cerr << "Invalid file metadata in directory archive." << std::endl;
            return 1;
        }

        fs::create_directories(outputPath.parent_path(), error);
        if (error) {
            std::cerr << "Failed to create extracted file directory: "
                      << error.message() << std::endl;
            return 1;
        }
        if (fs::exists(outputPath, error) || error) {
            std::cerr << "Archive file conflicts with an existing entry." << std::endl;
            return 1;
        }
        std::ofstream output(outputPath, std::ios::binary | std::ios::trunc);
        if (!output) {
            std::cerr << "Failed to create extracted file: "
                      << outputPath.string() << std::endl;
            return 1;
        }
        if (!extractFolderFile(archive, output, originalSize, uniqueCount)) {
            std::cerr << "Invalid or damaged file data in directory archive." << std::endl;
            return 1;
        }
        output.close();
        if (!output) {
            std::cerr << "Failed to finish extracted file: "
                      << outputPath.string() << std::endl;
            return 1;
        }
    }

    if (archive.peek() != std::char_traits<char>::eof() || archive.bad()) {
        std::cerr << "Unexpected trailing data in directory archive." << std::endl;
        return 1;
    }

    cleanup.keep = true;
    std::cout << "Directory extraction completed." << std::endl;
    std::cout << "Output: " << outputRoot.string() << std::endl;
    return 0;
}

bool isFolderArchive(const std::string& archivePath)
{
    std::ifstream archive(archivePath, std::ios::binary);
    std::array<char, FOLDER_ARCHIVE_MAGIC.size()> magic{};
    archive.read(magic.data(), static_cast<std::streamsize>(magic.size()));
    return archive.gcount() == static_cast<std::streamsize>(magic.size()) &&
           magic == FOLDER_ARCHIVE_MAGIC;
}

}



int main(int argc, char* argv[])
{   
    if(argc == 3) {
        std::string operation = argv[1];
        std::string filePath = argv[2];
        

    if (operation == "compress") {

        std::error_code statusError;
        const auto inputStatus = std::filesystem::symlink_status(filePath, statusError);

        if (statusError) {
            std::cerr << "Failed to inspect input path: " << statusError.message() << std::endl;
            return 1;
        }

        if (std::filesystem::is_regular_file(inputStatus)) {
            return compressFileFromPath(filePath);
        }

        if (!std::filesystem::is_directory(inputStatus)) {
            std::cerr << "Input path is not a regular file or directory." << std::endl;
            return 1;
        }

        std::string errorMessage;

        auto entries = collectDirectoryEntries(filePath, errorMessage);

        if (!entries) {
            std::cerr << errorMessage << std::endl;
            return 1;
        }
        return compressDirectoryFromPath(filePath, *entries);
    }
        else if (operation == "extract") {
            return extractFileFromPath(filePath);
        }
        else {
            std::cerr << "Invalid operation!" << std::endl;
            return 1;
        }
        return 0;
}


    // int choice;
    // using namespace std;
    // cout << "========== HUFFMAN COMPRESSOR ==========\n";
    // cout << "1. Compress a file\n";
    // cout << "2. Decompress a file\n";
    // cout << "Enter your choice: ";

    // std::cin >> choice;

    // // =====================================
    // // COMPRESSION
    // // =====================================

    // if (choice == 1)
    // {
    //     int fd1{};
    //     int fd2{};

    //     openFiles(fd1, fd2);

    //     int frequencies[256]{};
    //     int original_size = 0;

    //     unsigned char ch;
    //     int bytesRead;

    //     while ((bytesRead = _read(fd1, &ch, 1)) == 1)
    //     {
    //         frequencies[ch]++;
    //         original_size++;
    //     }

    //     if (bytesRead == -1)
    //     {
    //         perror("Failed to read input file");
    //         _close(fd1);
    //         _close(fd2);
    //         return 1;
    //     }

    //     char arr[256];
    //     int freq[256];

    //     int unique_size = 0;

    //     for (int i = 0; i < 256; i++)
    //     {
    //         if (frequencies[i] > 0)
    //         {
    //             arr[unique_size] = static_cast<char>(i);
    //             freq[unique_size] = frequencies[i];

    //             unique_size++;
    //         }
    //     }

    //     if (unique_size < 2)
    //     {
    //         std::cerr << "Need at least two unique characters.\n";
    //         _close(fd1);
    //         _close(fd2);
    //         return 1;
    //     }
    //     Node* root = buildHuffmanTree(arr, freq, unique_size);

    //     if (root == nullptr)
    //     {
    //         std::cerr << "Failed to build Huffman tree.\n";
    //         _close(fd1);
    //         _close(fd2);
    //         return 1;
    //     }

    //     _write(fd2, &original_size, sizeof(int));
    //     _write(fd2, &unique_size, sizeof(int));

    //     int t[MAX]{};

    //     front = nullptr;
    //     rear = nullptr;

    //     printCodesIntoFile(fd2, root, t, 0);

    //     _lseek(fd1, 0, SEEK_SET);

    //     compressFile(fd1, fd2, 0);

    //     cout << "\nCompression completed!\n";

    //     _close(fd1);
    //     _close(fd2);
    // }

    // else if (choice == 2) {

    //     int fd1 = _open(
    //         "sample-compressed.txt",
    //         _O_RDONLY | _O_BINARY
    //     );

    //     if (fd1 == -1)
    //     {
    //         perror("Failed to open compressed file");
    //         return 1;
    //     }

    //     int fd2 = _open(
    //         "sample-decompressed.txt",
    //         _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY,
    //         _S_IREAD | _S_IWRITE
    //     );

    //     if (fd2 == -1) {
    //         perror("Failed to open output file");
    //         _close(fd1);
    //         return 1;
    //     }


    //     int original_size;

    //     if (_read(fd1, &original_size, sizeof(int)) != sizeof(int)) {
    //         cerr << "Failed to read original file size\n";
    //         _close(fd1);
    //         _close(fd2);
    //         return 1;
    //     }

    //     int unique_size;

    //     if (_read(fd1, &unique_size, sizeof(int)) != sizeof(int)) {
    //         cerr << "Failed to read unique character count\n";
    //         _close(fd1);
    //         _close(fd2);
    //         return 1;
    //     }

    //     cout << "Original size: " << original_size << '\n';
    //     cout << "Unique characters: " << unique_size << '\n';

    //     Tree* root = ReBuildHuffmanTree(fd1, unique_size);

    //     if (root == nullptr) {
    //         cerr << "Tree reconstruction failed!\n";
    //         return 1;
    //     }

    //     cout << "Root: " << root << '\n';
    //     cout << "Left child: " << root->f << '\n';
    //     cout << "Right child: " << root->r << '\n';    

    //     if (original_size > 0 && root == nullptr) {
    //         cerr << "Failed to rebuild Huffman tree\n";
    //         _close(fd1);
    //         _close(fd2);
    //         return 1;
    //     }

    //     decompressFile(fd1, fd2, original_size, root);

    //     cout << "\nDecompression completed!\n";
    //     destroyTree(root);

    //     _close(fd1);
    //     _close(fd2);
    // }

    // else {
    //     cout << "Invalid choice!\n";
    //     return 1;
    // }

    // return 0;
}