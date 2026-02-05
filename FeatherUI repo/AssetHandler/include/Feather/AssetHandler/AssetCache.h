#pragma once

#include "BaseFile.h"
#include "AssetLoader.h"

#include <unordered_map>
#include <optional>
#include <functional>
#include <shared_mutex>
#include "Feather/Core/Logger.h"

struct CacheEntry
{
    //Core::Shared<AssetType> Asset;

    //std::optional<LoaderType::Metadata> FileMetaData;
    //bool HotReload = false;
    //std::optional<FileWatcher> FileWatcher;
};

namespace Feather::AssetHandler
{
    template<typename LoaderType>
    class AssetCache : public LoaderType
    {
    public:
        using FileType = typename LoaderType::FileType;
        using AssetDataType = typename LoaderType::AssetDataType;
        using AssetType = typename LoaderType::AssetType;
        using DescType = typename LoaderType::DescType;
        using AssetHandle = AssetType::InstanceIDProvider::InstanceID_t;

        explicit AssetCache(FileHashValidationLevel validationLevel = FileHashValidationLevel::Metadata)
            : LoaderType() , m_ValidationLevel(validationLevel) {}

        void ClearAll()
        {
            std::unique_lock lock1(m_FileCacheMutex);
            std::unique_lock lock2(m_AssetDataCacheMutex);
            std::unique_lock lock3(m_AssetCacheMutex);

            m_FileCache.clear();
            m_AssetDataCache.clear();
            m_AssetCache.clear();
            m_AssetDeduplicationCache.clear();
        }

        void SetValidationLevel(FileHashValidationLevel level)
        {
            std::unique_lock lock(m_ConfigMutex);
            m_ValidationLevel = level;
        }

        FileHashValidationLevel GetValidationLevel() const
        {
            std::shared_lock lock(m_ConfigMutex);
            return m_ValidationLevel;
        }

        Core::Weak<AssetType> GetAsset(AssetHandle handle) const
        {
            std::shared_lock lock(m_AssetCacheMutex);

            auto it = m_AssetCache.find(handle);
            if (it != m_AssetCache.end())
                return it->second;

            return Core::Weak<AssetType>{};
        }

        Core::Shared<AssetType> GetAssetShared(AssetHandle handle) const
        {
            std::shared_lock lock(m_AssetCacheMutex);

            auto it = m_AssetCache.find(handle);
            if (it != m_AssetCache.end())
                return it->second;

            return nullptr;
        }

        bool DeleteAsset(AssetHandle handle)
        {
            std::unique_lock lock(m_AssetCacheMutex);

            // Get the asset before erasing
            auto it = m_AssetCache.find(handle);
            if (it == m_AssetCache.end())
                return false;

            // Get hash to remove from deduplication cache
            uint64_t hash = it->second->GenerateHash();

            // Remove from both caches
            m_AssetCache.erase(it);
            m_AssetDeduplicationCache.erase(hash);

            return true;
        }

    protected:
        virtual Core::Shared<FileType> StoreAssetFile(FileType&& file) override
        {
            // Generate hash based on validation level
            FileHashValidationLevel level;
            {
                std::shared_lock lock(m_ConfigMutex);
                level = m_ValidationLevel;
            }

            // IMPORTANT: Generate hash BEFORE moving the file!
            uint64_t hash = file.GenerateHash(level);

            // Check cache first (read lock - multiple readers allowed)
            {
                std::shared_lock lock(m_FileCacheMutex);
                auto it = m_FileCache.find(hash);
                if (it != m_FileCache.end())
                    return it->second;  // Cache hit!
            }

            // Cache miss - store new file (write lock - exclusive access)
            {
                std::unique_lock lock(m_FileCacheMutex);

                // Double-check after acquiring write lock
                // (another thread might have inserted while we waited)
                auto it = m_FileCache.find(hash);
                if (it != m_FileCache.end())
                    return it->second;

                // Now move the file into shared_ptr
                auto sharedFile = Core::MakeShared<FileType>(std::move(file));
                m_FileCache.emplace(hash, sharedFile);
                return sharedFile;
            }
        }

        virtual Core::Shared<AssetDataType> StoreAssetData(AssetDataType&& assetData) override
        {
            // IMPORTANT: Generate hash BEFORE moving!
            uint64_t hash = assetData.GenerateHash();

            // Check cache first (read lock)
            {
                std::shared_lock lock(m_AssetDataCacheMutex);
                auto it = m_AssetDataCache.find(hash);
                if (it != m_AssetDataCache.end())
                    return it->second;  // Cache hit!
            }

            // Cache miss - store new data (write lock)
            {
                std::unique_lock lock(m_AssetDataCacheMutex);

                // Double-check after acquiring write lock
                auto it = m_AssetDataCache.find(hash);
                if (it != m_AssetDataCache.end())
                    return it->second;

                auto sharedData = Core::MakeShared<AssetDataType>(std::move(assetData));
                m_AssetDataCache.emplace(hash, sharedData);
                return sharedData;
            }
        }

        virtual Core::Shared<AssetType> StoreAsset(AssetType&& asset) override
        {
            // IMPORTANT: Generate hash BEFORE moving!
            uint64_t hash = asset.GenerateHash();

            // Check deduplication cache first (read lock)
            {
                std::shared_lock lock(m_AssetCacheMutex);
                auto it = m_AssetDeduplicationCache.find(hash);
                if (it != m_AssetDeduplicationCache.end())
                    return it->second;  // Cache hit!
            }

            // Cache miss - store new asset (write lock)
            {
                std::unique_lock lock(m_AssetCacheMutex);

                // Double-check after acquiring write lock
                auto it = m_AssetDeduplicationCache.find(hash);
                if (it != m_AssetDeduplicationCache.end())
                    return it->second;

                auto sharedAsset = Core::MakeShared<AssetType>(std::move(asset));
                AssetHandle handle = sharedAsset->GetInstanceID();

                // Store in both caches
                m_AssetDeduplicationCache.emplace(hash, sharedAsset);
                m_AssetCache.emplace(handle, sharedAsset);

                return sharedAsset;
            }
        }

    private:
        FileHashValidationLevel m_ValidationLevel;
        mutable std::shared_mutex m_ConfigMutex;

		std::unordered_map<uint64_t, Core::Shared<FileType>> m_FileCache; // File hash
		std::unordered_map<uint64_t, Core::Shared<AssetDataType>> m_AssetDataCache; // Data hash

        std::unordered_map<uint64_t, Core::Shared<AssetType>> m_AssetDeduplicationCache; // Desc hash
        std::unordered_map<AssetHandle, Core::Shared<AssetType>> m_AssetCache;

        mutable std::shared_mutex m_AssetDataCacheMutex;
        mutable std::shared_mutex m_FileCacheMutex;
        mutable std::shared_mutex m_AssetCacheMutex;
    };

    class Texture3D
    {
    public:
        void* shader_resource_view;
        bool operator==(const Texture3D&) const = default;
    };

    /*
    template<typename T>
    class AssetCache
    {
    private:
        struct CacheEntry
        {
            Core::Shared<T> Asset;
            std::optional<FileMetadata> FileMetadata;
            std::optional<size_t> ContentHash;
        };

        using FilePathCache = std::unordered_map<std::string, CacheEntry>;
        using ContentHashCache = std::unordered_map<size_t, Core::Shared<T>>;
        //using CompareFunc = std::function<bool(const T&, const T&)>;
        //using HashFunc = std::function<size_t(const T&)>;
        using ShouldCacheFunc = std::function<bool(const T& existing, const T& newAsset, const std::optional<FileMetadata>& existingMeta, const std::optional<FileMetadata>& newMeta)>;

        FilePathCache m_FilePathCache;
        ContentHashCache m_ContentHashCache;
        CompareFunc m_DefaultCompareFunc;
        HashFunc m_HashFunc;

        Core::FResult<FileMetadata, AssetError> GetFileMetadata(const std::string& filePath)
        {
            try
            {
                if (!std::filesystem::exists(filePath))
                {
                    FEATHER_LOG_ERROR("File does not exist: {}", filePath);
                    return std::unexpected(AssetError::FileNotFound);
                }

                auto metadata = FileMetadata
                {
                    .DateModified = std::filesystem::last_write_time(filePath),
                    .FileSize = std::filesystem::file_size(filePath),
                    .FilePath = filePath
                };

                FEATHER_LOG_TRACE("File metadata retrieved: {} (size: {} bytes)", filePath, metadata.FileSize);
                return metadata;
            }
            catch (const std::filesystem::filesystem_error& ex)
            {
                FEATHER_LOG_ERROR("Filesystem error for file {}: {}", filePath, ex.what());
                return std::unexpected(AssetError::FileSystemError);
            }
        }

    public:
        AssetCache(std::optional<CompareFunc> compareFunc = std::nullopt,
            std::optional<HashFunc> hashFunc = std::nullopt)
            : m_DefaultCompareFunc(compareFunc.value_or([](const T& a, const T& b)
                {
                    if constexpr (requires { a == b; })
                        return a == b;
                    else
                        return false;
                })),
            m_HashFunc(hashFunc.value_or([](const T&) { return 0; }))
        {
            FEATHER_LOG_TRACE("AssetCache created for type: {}", typeid(T).name());
        }

        ~AssetCache()
        {
            FEATHER_LOG_TRACE("AssetCache destroyed for type: {} (cached {} file entries, {} content hashes)",
                typeid(T).name(), m_FilePathCache.size(), m_ContentHashCache.size());
        }

        Core::FResult<Core::Shared<T>, AssetError> LoadFromFile(const std::string& filePath)
        {
            //FEATHER_LOG_FUNCTION();
            FEATHER_LOG_DEBUG("Loading asset from file: {}", filePath);

            // Stage 1: Check if file exists first - early out if missing
            if (!std::filesystem::exists(filePath))
            {
                FEATHER_LOG_ERROR("File does not exist: {}", filePath);

                // Remove from cache if it was previously cached
                if (auto cacheIterator = m_FilePathCache.find(filePath); cacheIterator != m_FilePathCache.end())
                {
                    FEATHER_LOG_DEBUG("Removing cached entry for deleted file: {}", filePath);
                    m_FilePathCache.erase(cacheIterator);
                }

                return std::unexpected(AssetError::FileNotFound);
            }

            // Stage 2: File exists, check cache
            if (auto cacheIterator = m_FilePathCache.find(filePath); cacheIterator != m_FilePathCache.end())
            {
                FEATHER_LOG_TRACE("Found cached entry for file: {}", filePath);
                auto& cacheEntry = cacheIterator->second;

                if (cacheEntry.FileMetadata)
                {
                    auto currentMetadataResult = GetFileMetadata(filePath);
                    if (!currentMetadataResult)
                    {
                        FEATHER_LOG_ERROR("Failed to get current file metadata for: {}", filePath);
                        return std::unexpected(currentMetadataResult.error());
                    }

                    if (*cacheEntry.FileMetadata == *currentMetadataResult)
                    {
                        FEATHER_LOG_TRACE("File metadata unchanged, returning cached asset: {}", filePath);
                        return cacheEntry.Asset;
                    }
                    else
                    {
                        FEATHER_LOG_DEBUG("File metadata changed, reloading: {}", filePath);
                    }
                }
            }
            else
            {
                FEATHER_LOG_TRACE("No cached entry found for file: {}", filePath);
            }

            // Stage 3: Load asset
            FEATHER_LOG_DEBUG("Loading asset data from file: {}", filePath);
            auto loadResult = AssetManager::LoadFromFile<T>(filePath);
            if (!loadResult)
            {
                FEATHER_LOG_ERROR("Failed to load asset from file: {}", filePath);
                return std::unexpected(AssetError::LoadFailed);
            }

            auto newAsset = Core::MakeShared<T>(std::move(*loadResult));
            FEATHER_LOG_TRACE("Asset loaded successfully from file: {}", filePath);

            // Stage 4: Content hash check
            if (m_HashFunc)
            {
                size_t contentHash = m_HashFunc(*newAsset);
                FEATHER_LOG_TRACE("Computed content hash: {} for file: {}", contentHash, filePath);

                if (auto hashIterator = m_ContentHashCache.find(contentHash); hashIterator != m_ContentHashCache.end())
                {
                    FEATHER_LOG_DEBUG("Found existing asset with same content hash: {}, reusing cached asset", contentHash);

                    // Same content exists! Update file path mapping
                    auto metadataResult = GetFileMetadata(filePath);
                    if (!metadataResult)
                    {
                        FEATHER_LOG_ERROR("Failed to get file metadata for content hash update: {}", filePath);
                        return std::unexpected(metadataResult.error());
                    }

                    CacheEntry cacheEntry
                    {
                        .Asset = hashIterator->second,
                        .FileMetadata = *metadataResult,
                        .ContentHash = contentHash
                    };
                    m_FilePathCache[filePath] = cacheEntry;
                    FEATHER_LOG_TRACE("Updated file path cache mapping for: {}", filePath);
                    return hashIterator->second;
                }
                else
                {
                    FEATHER_LOG_TRACE("New unique content hash: {}, caching asset", contentHash);
                    m_ContentHashCache[contentHash] = newAsset;
                }
            }
            else
            {
                FEATHER_LOG_TRACE("No hash function provided, skipping content hash check");
            }

            // Stage 5: Cache new entry
            auto metadataResult = GetFileMetadata(filePath);
            if (!metadataResult)
            {
                FEATHER_LOG_ERROR("Failed to get file metadata for new cache entry: {}", filePath);
                return std::unexpected(metadataResult.error());
            }

            CacheEntry cacheEntry
            {
                .Asset = newAsset,
                .FileMetadata = *metadataResult,
                .ContentHash = m_HashFunc ? std::optional(m_HashFunc(*newAsset)) : std::nullopt
            };
            m_FilePathCache[filePath] = cacheEntry;

            FEATHER_LOG_INFO("Successfully loaded and cached new asset from file: {}", filePath);
            return newAsset;
        }

        Core::FResult<Core::Shared<T>, AssetError> LoadFromMemory(const uint8_t* data, size_t dataSize)
        {
            //FEATHER_LOG_FUNCTION();
            FEATHER_LOG_DEBUG("Loading asset from memory (size: {} bytes)", dataSize);

            if (!data || dataSize == 0)
            {
                FEATHER_LOG_ERROR("Invalid memory data: data={}, size={}",
                    static_cast<const void*>(data), dataSize);
                return std::unexpected(AssetError::InvalidData);
            }

            auto loadResult = AssetManager::LoadFromMemory<T>(data, dataSize);
            if (!loadResult)
            {
                FEATHER_LOG_ERROR("Failed to load asset from memory (size: {} bytes)", dataSize);
                return std::unexpected(AssetError::LoadFailed);
            }

            auto newAsset = Core::MakeShared<T>(std::move(*loadResult));
            FEATHER_LOG_TRACE("Asset loaded successfully from memory");

            // Content hash check
            if (m_HashFunc)
            {
                size_t contentHash = m_HashFunc(*newAsset);
                FEATHER_LOG_TRACE("Computed content hash: {} for memory asset", contentHash);

                if (auto hashIterator = m_ContentHashCache.find(contentHash); hashIterator != m_ContentHashCache.end())
                {
                    FEATHER_LOG_DEBUG("Found existing asset with same content hash: {}, reusing cached asset", contentHash);
                    return hashIterator->second;
                }
                else
                {
                    FEATHER_LOG_TRACE("New unique content hash: {}, caching memory asset", contentHash);
                    m_ContentHashCache[contentHash] = newAsset;
                }
            }
            else
            {
                FEATHER_LOG_TRACE("No hash function provided, skipping content hash check for memory asset");
            }

            FEATHER_LOG_INFO("Successfully loaded asset from memory (size: {} bytes)", dataSize);
            return newAsset;
        }

        template<typename CreateFunc>
        Core::FResult<Core::Shared<T>, AssetError> GetOrCreate(CreateFunc&& createFunc)
        {
            //FEATHER_LOG_FUNCTION();
            FEATHER_LOG_DEBUG("Creating asset using custom creation function");

            try
            {
                auto newAsset = Core::MakeShared<T>(createFunc());
                FEATHER_LOG_TRACE("Asset created successfully using custom function");

                if (m_HashFunc)
                {
                    size_t contentHash = m_HashFunc(*newAsset);
                    FEATHER_LOG_TRACE("Computed content hash: {} for custom-created asset", contentHash);

                    if (auto hashIterator = m_ContentHashCache.find(contentHash); hashIterator != m_ContentHashCache.end())
                    {
                        FEATHER_LOG_DEBUG("Found existing asset with same content hash: {}, reusing cached asset", contentHash);
                        return hashIterator->second;
                    }
                    else
                    {
                        FEATHER_LOG_TRACE("New unique content hash: {}, caching custom-created asset", contentHash);
                        m_ContentHashCache[contentHash] = newAsset;
                    }
                }
                else
                {
                    FEATHER_LOG_TRACE("No hash function provided, skipping content hash check for custom asset");
                }

                FEATHER_LOG_INFO("Successfully created and cached custom asset");
                return newAsset;
            }
            catch (const std::exception& ex)
            {
                FEATHER_LOG_ERROR("Exception during custom asset creation: {}", ex.what());
                return std::unexpected(AssetError::CreateFailed);
            }
            catch (...)
            {
                FEATHER_LOG_ERROR("Unknown exception during custom asset creation");
                return std::unexpected(AssetError::CreateFailed);
            }
        }

        void Clear()
        {
            FEATHER_LOG_DEBUG("Clearing asset cache for type: {} ({} file entries, {} content hashes)",
                typeid(T).name(), m_FilePathCache.size(), m_ContentHashCache.size());
            m_FilePathCache.clear();
            m_ContentHashCache.clear();
        }

        void RemoveFile(const std::string& filePath)
        {
            if (auto cacheIterator = m_FilePathCache.find(filePath); cacheIterator != m_FilePathCache.end())
            {
                FEATHER_LOG_DEBUG("Manually removing cached entry for file: {}", filePath);
                m_FilePathCache.erase(cacheIterator);
            }
            else
            {
                FEATHER_LOG_TRACE("No cached entry found to remove for file: {}", filePath);
            }
        }

        size_t GetCacheSize() const
        {
            return m_FilePathCache.size() + m_ContentHashCache.size();
        }

        size_t GetFileCacheSize() const
        {
            return m_FilePathCache.size();
        }

        size_t GetContentCacheSize() const
        {
            return m_ContentHashCache.size();
        }
    };
    */
}