#pragma once

#include "CoreMinimal.h"
#include "Async/AsyncFileHandle.h"
#include "Async/MappedFileHandle.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "Misc/Paths.h"
#include "Misc/ScopeRWLock.h"

/** Read-only file handle over a shared in-memory buffer. */
class FMemoryReadFileHandle final : public IFileHandle
{
public:
	explicit FMemoryReadFileHandle(TSharedPtr<const TArray<uint8>, ESPMode::ThreadSafe> InData)
		: Data(MoveTemp(InData))
	{
	}

	virtual int64 Tell() override { return Position; }
	virtual int64 Size() override { return Data->Num(); }

	virtual bool Seek(int64 NewPosition) override
	{
		if (NewPosition < 0 || NewPosition > Data->Num())
		{
			return false;
		}
		Position = NewPosition;
		return true;
	}

	virtual bool SeekFromEnd(int64 NewPositionRelativeToEnd = 0) override
	{
		return Seek(Data->Num() + NewPositionRelativeToEnd);
	}

	virtual bool Read(uint8* Destination, int64 BytesToRead) override
	{
		if (!ReadAt(Destination, BytesToRead, Position))
		{
			return false;
		}
		Position += BytesToRead;
		return true;
	}

	virtual bool ReadAt(uint8* Destination, int64 BytesToRead, int64 Offset) override
	{
		if (BytesToRead < 0 || Offset < 0 || Offset + BytesToRead > Data->Num())
		{
			return false;
		}
		FMemory::Memcpy(Destination, Data->GetData() + Offset, BytesToRead);
		return true;
	}

	virtual bool Write(const uint8* Source, int64 BytesToWrite) override { return false; }
	virtual bool Flush(const bool bFullFlush = false) override { return true; }
	virtual bool Truncate(int64 NewSize) override { return false; }

private:
	TSharedPtr<const TArray<uint8>, ESPMode::ThreadSafe> Data;
	int64 Position = 0;
};

/**
 * Platform file layer that replaces reads of one file (TargetPath) with another
 * (SourcePath) plus a prefix, and passes everything else to the layer below. The
 * engine reads shader source through FFileHelper, so this replaces the shader
 * without touching the file on disk.
 *
 * SourcePath is re-read on every open, so edits to it are picked up by the next
 * shader file cache flush (e.g. "RecompileShaders Changed").
 */
class FShaderOverridePlatformFile final : public IPlatformFile
{
public:
	FShaderOverridePlatformFile(const FString& InTargetPath, const FString& InSourcePath)
		: TargetPath(Normalize(InTargetPath))
		, TargetFilename(FPaths::GetCleanFilename(InTargetPath))
		, SourcePath(InSourcePath)
	{
	}

	/** Sets the text placed before the source file. Returns false if it was already set to this. */
	bool SetPrefix(const FString& NewPrefix)
	{
		FTCHARToUTF8 Utf8(*NewPrefix);
		TArray<uint8> Bytes((const uint8*)Utf8.Get(), Utf8.Length());

		FWriteScopeLock Lock(PrefixLock);
		if (bEnabled && Prefix == Bytes)
		{
			return false;
		}
		Prefix = MoveTemp(Bytes);
		bEnabled = true;
		return true;
	}

	//~ For visibility of overloads we don't override
	using IPlatformFile::IterateDirectory;
	using IPlatformFile::IterateDirectoryRecursively;
	using IPlatformFile::IterateDirectoryStat;
	using IPlatformFile::IterateDirectoryStatRecursively;

	virtual bool Initialize(IPlatformFile* Inner, const TCHAR* CmdLine) override
	{
		LowerLevel = Inner;
		return LowerLevel != nullptr;
	}
	virtual IPlatformFile* GetLowerLevel() override { return LowerLevel; }
	virtual void SetLowerLevel(IPlatformFile* NewLowerLevel) override { LowerLevel = NewLowerLevel; }
	virtual const TCHAR* GetName() const override { return TEXT("TonemappingPluginVShaderOverride"); }

	// Intercepted calls
	virtual int64 FileSize(const TCHAR* Filename) override
	{
		if (TSharedPtr<const TArray<uint8>, ESPMode::ThreadSafe> Override = FindOverride(Filename))
		{
			return Override->Num();
		}
		return LowerLevel->FileSize(Filename);
	}
	virtual FFileStatData GetStatData(const TCHAR* FilenameOrDirectory) override
	{
		FFileStatData StatData = LowerLevel->GetStatData(FilenameOrDirectory);
		if (TSharedPtr<const TArray<uint8>, ESPMode::ThreadSafe> Override = FindOverride(FilenameOrDirectory))
		{
			StatData.FileSize = Override->Num();
		}
		return StatData;
	}
	virtual IFileHandle* OpenRead(const TCHAR* Filename, bool bAllowWrite = false) override
	{
		if (TSharedPtr<const TArray<uint8>, ESPMode::ThreadSafe> Override = FindOverride(Filename))
		{
			return new FMemoryReadFileHandle(MoveTemp(Override));
		}
		return LowerLevel->OpenRead(Filename, bAllowWrite);
	}
	virtual FFileOpenResult OpenRead(const TCHAR* Filename, EOpenReadFlags Flags) override
	{
		if (TSharedPtr<const TArray<uint8>, ESPMode::ThreadSafe> Override = FindOverride(Filename))
		{
			return MakeValue(new FMemoryReadFileHandle(MoveTemp(Override)));
		}
		return LowerLevel->OpenRead(Filename, Flags);
	}
	virtual IFileHandle* OpenReadNoBuffering(const TCHAR* Filename, bool bAllowWrite = false) override
	{
		if (TSharedPtr<const TArray<uint8>, ESPMode::ThreadSafe> Override = FindOverride(Filename))
		{
			return new FMemoryReadFileHandle(MoveTemp(Override));
		}
		return LowerLevel->OpenReadNoBuffering(Filename, bAllowWrite);
	}
	virtual FFileOpenResult OpenReadNoBuffering(const TCHAR* Filename, EOpenReadFlags Flags) override
	{
		if (TSharedPtr<const TArray<uint8>, ESPMode::ThreadSafe> Override = FindOverride(Filename))
		{
			return MakeValue(new FMemoryReadFileHandle(MoveTemp(Override)));
		}
		return LowerLevel->OpenReadNoBuffering(Filename, Flags);
	}

	// Pass-through calls
	virtual void InitializeAfterSetActive() override { LowerLevel->InitializeAfterSetActive(); }
	virtual void InitializeAfterProjectFilePath() override { LowerLevel->InitializeAfterProjectFilePath(); }
	virtual void MakeUniquePakFilesForTheseFiles(const TArray<TArray<FString>>& InFiles) override { LowerLevel->MakeUniquePakFilesForTheseFiles(InFiles); }
	virtual void InitializeNewAsyncIO() override { LowerLevel->InitializeNewAsyncIO(); }
	virtual void AddLocalDirectories(TArray<FString>& LocalDirectories) override { LowerLevel->AddLocalDirectories(LocalDirectories); }
	virtual void BypassSecurity(bool bInBypass) override { LowerLevel->BypassSecurity(bInBypass); }
	virtual void Tick() override { LowerLevel->Tick(); }
	virtual void SetSandboxEnabled(bool bInEnabled) override { LowerLevel->SetSandboxEnabled(bInEnabled); }
	virtual bool IsSandboxEnabled() const override { return LowerLevel->IsSandboxEnabled(); }

	virtual bool FileExists(const TCHAR* Filename) override { return LowerLevel->FileExists(Filename); }
	virtual bool DeleteFile(const TCHAR* Filename) override { return LowerLevel->DeleteFile(Filename); }
	virtual bool DeleteFiles(const TArrayView<const TCHAR*>& Filenames) override { return LowerLevel->DeleteFiles(Filenames); }
	virtual bool IsReadOnly(const TCHAR* Filename) override { return LowerLevel->IsReadOnly(Filename); }
	virtual bool MoveFile(const TCHAR* To, const TCHAR* From) override { return LowerLevel->MoveFile(To, From); }
	virtual bool SetReadOnly(const TCHAR* Filename, bool bNewReadOnlyValue) override { return LowerLevel->SetReadOnly(Filename, bNewReadOnlyValue); }
	virtual FDateTime GetTimeStamp(const TCHAR* Filename) override { return LowerLevel->GetTimeStamp(Filename); }
	virtual void SetTimeStamp(const TCHAR* Filename, FDateTime DateTime) override { LowerLevel->SetTimeStamp(Filename, DateTime); }
	virtual FDateTime GetAccessTimeStamp(const TCHAR* Filename) override { return LowerLevel->GetAccessTimeStamp(Filename); }
	virtual FString GetFilenameOnDisk(const TCHAR* Filename) override { return LowerLevel->GetFilenameOnDisk(Filename); }
	virtual ESymlinkResult IsSymlink(const TCHAR* Filename) override { return LowerLevel->IsSymlink(Filename); }
	virtual bool HasMarkOfTheWeb(FStringView Filename, FString* OutSourceURL = nullptr) override { return LowerLevel->HasMarkOfTheWeb(Filename, OutSourceURL); }
	virtual bool SetMarkOfTheWeb(FStringView Filename, bool bNewStatus, const FString* InSourceURL = nullptr) override { return LowerLevel->SetMarkOfTheWeb(Filename, bNewStatus, InSourceURL); }

	virtual IFileHandle* OpenWrite(const TCHAR* Filename, bool bAppend = false, bool bAllowRead = false) override { return LowerLevel->OpenWrite(Filename, bAppend, bAllowRead); }
	virtual FFileOpenResult OpenWrite(const TCHAR* Filename, EOpenWriteFlags Flags) override { return LowerLevel->OpenWrite(Filename, Flags); }
	virtual FFileOpenAsyncResult OpenAsyncRead(const TCHAR* Filename, EOpenReadFlags Flags) override { return LowerLevel->OpenAsyncRead(Filename, Flags); }
	virtual IAsyncReadFileHandle* OpenAsyncRead(const TCHAR* Filename, bool bAllowWrite = false) override { return LowerLevel->OpenAsyncRead(Filename, bAllowWrite); }
	virtual void SetAsyncMinimumPriority(EAsyncIOPriorityAndFlags MinPriority) override { LowerLevel->SetAsyncMinimumPriority(MinPriority); }
	virtual FOpenMappedResult OpenMappedEx(const TCHAR* Filename, EOpenReadFlags OpenOptions = EOpenReadFlags::None, int64 MaximumSize = 0) override { return LowerLevel->OpenMappedEx(Filename, OpenOptions, MaximumSize); }
	virtual FOpenMappedResult OpenMappedEx2(const TCHAR* Filename, EOpenMappedFlags OpenOptions = EOpenMappedFlags::None, int64 MaximumSize = 0) override { return LowerLevel->OpenMappedEx2(Filename, OpenOptions, MaximumSize); }

	virtual bool DirectoryExists(const TCHAR* Directory) override { return LowerLevel->DirectoryExists(Directory); }
	virtual bool CreateDirectory(const TCHAR* Directory) override { return LowerLevel->CreateDirectory(Directory); }
	virtual bool DeleteDirectory(const TCHAR* Directory) override { return LowerLevel->DeleteDirectory(Directory); }
	virtual bool IterateDirectory(const TCHAR* Directory, FDirectoryVisitor& Visitor) override { return LowerLevel->IterateDirectory(Directory, Visitor); }
	virtual bool IterateDirectoryRecursively(const TCHAR* Directory, FDirectoryVisitor& Visitor) override { return LowerLevel->IterateDirectoryRecursively(Directory, Visitor); }
	virtual bool IterateDirectoryStat(const TCHAR* Directory, FDirectoryStatVisitor& Visitor) override { return LowerLevel->IterateDirectoryStat(Directory, Visitor); }
	virtual bool IterateDirectoryStatRecursively(const TCHAR* Directory, FDirectoryStatVisitor& Visitor) override { return LowerLevel->IterateDirectoryStatRecursively(Directory, Visitor); }
	virtual void FindFiles(TArray<FString>& FoundFiles, const TCHAR* Directory, const TCHAR* FileExtension) override { LowerLevel->FindFiles(FoundFiles, Directory, FileExtension); }
	virtual void FindFilesRecursively(TArray<FString>& FoundFiles, const TCHAR* Directory, const TCHAR* FileExtension) override { LowerLevel->FindFilesRecursively(FoundFiles, Directory, FileExtension); }
	virtual bool DeleteDirectoryRecursively(const TCHAR* Directory) override { return LowerLevel->DeleteDirectoryRecursively(Directory); }
	virtual bool CreateDirectoryTree(const TCHAR* Directory) override { return LowerLevel->CreateDirectoryTree(Directory); }
	virtual bool CopyFile(const TCHAR* To, const TCHAR* From, EPlatformFileRead ReadFlags = EPlatformFileRead::None, EPlatformFileWrite WriteFlags = EPlatformFileWrite::None) override { return LowerLevel->CopyFile(To, From, ReadFlags, WriteFlags); }
	virtual bool CopyDirectoryTree(const TCHAR* DestinationDirectory, const TCHAR* Source, bool bOverwriteAllExisting) override { return LowerLevel->CopyDirectoryTree(DestinationDirectory, Source, bOverwriteAllExisting); }
	virtual void GetTimeStampPair(const TCHAR* PathA, const TCHAR* PathB, FDateTime& OutTimeStampA, FDateTime& OutTimeStampB) override { LowerLevel->GetTimeStampPair(PathA, PathB, OutTimeStampA, OutTimeStampB); }
	virtual FDateTime GetTimeStampLocal(const TCHAR* Filename) override { return LowerLevel->GetTimeStampLocal(Filename); }
	virtual FString ConvertToAbsolutePathForExternalAppForRead(const TCHAR* Filename) override { return LowerLevel->ConvertToAbsolutePathForExternalAppForRead(Filename); }
	virtual FString ConvertToAbsolutePathForExternalAppForWrite(const TCHAR* Filename) override { return LowerLevel->ConvertToAbsolutePathForExternalAppForWrite(Filename); }
	virtual bool SendMessageToServer(const TCHAR* Message, IFileServerMessageHandler* Handler) override { return LowerLevel->SendMessageToServer(Message, Handler); }
	virtual bool DoesCreatePublicFiles() override { return LowerLevel->DoesCreatePublicFiles(); }
	virtual void SetCreatePublicFiles(bool bCreatePublicFiles) override { LowerLevel->SetCreatePublicFiles(bCreatePublicFiles); }
	virtual int64 GetAllowedBytesToWriteThrottledStorage(const TCHAR* DestinationPath = nullptr) override { return LowerLevel->GetAllowedBytesToWriteThrottledStorage(DestinationPath); }

	virtual bool FileJournalIsAvailable(const TCHAR* VolumeOrPath = nullptr, ELogVerbosity::Type* OutErrorLevel = nullptr, FString* OutError = nullptr) override
	{
		return LowerLevel->FileJournalIsAvailable(VolumeOrPath, OutErrorLevel, OutError);
	}
	virtual uint64 FileJournalGetMaximumSize(const TCHAR* VolumeOrPath = nullptr, ELogVerbosity::Type* OutErrorLevel = nullptr, FString* OutError = nullptr) const override
	{
		return LowerLevel->FileJournalGetMaximumSize(VolumeOrPath, OutErrorLevel, OutError);
	}
	virtual EFileJournalResult FileJournalGetLatestEntry(const TCHAR* VolumeName, FFileJournalId& OutJournalId, FFileJournalEntryHandle& OutEntryHandle, FString* OutError = nullptr) override
	{
		return LowerLevel->FileJournalGetLatestEntry(VolumeName, OutJournalId, OutEntryHandle, OutError);
	}
	virtual bool FileJournalIterateDirectory(const TCHAR* Directory, FDirectoryJournalVisitorFunc Visitor, FString* OutError = nullptr) override
	{
		return LowerLevel->FileJournalIterateDirectory(Directory, Visitor, OutError);
	}
	virtual FFileJournalData FileJournalGetFileData(const TCHAR* FilenameOrDirectory, FString* OutError = nullptr) override
	{
		return LowerLevel->FileJournalGetFileData(FilenameOrDirectory, OutError);
	}
	virtual EFileJournalResult FileJournalReadModified(const TCHAR* VolumeName, const FFileJournalId& JournalIdOfStartingEntry, const FFileJournalEntryHandle& StartingJournalEntry,
		TMap<FFileJournalFileHandle, FString>& KnownDirectories, TSet<FString>& OutModifiedDirectories, FFileJournalEntryHandle& OutNextJournalEntry, FString* OutError = nullptr) override
	{
		return LowerLevel->FileJournalReadModified(VolumeName, JournalIdOfStartingEntry, StartingJournalEntry, KnownDirectories, OutModifiedDirectories, OutNextJournalEntry, OutError);
	}
	virtual FString FileJournalGetVolumeName(FStringView InPath) override
	{
		return LowerLevel->FileJournalGetVolumeName(InPath);
	}

private:
	static FString Normalize(const TCHAR* Path)
	{
		FString Result = FPaths::ConvertRelativePathToFull(Path);
		FPaths::NormalizeFilename(Result);
		return Result;
	}
	static FString Normalize(const FString& Path) { return Normalize(*Path); }

	/** Returns the replacement contents if Filename is the target, otherwise null. */
	TSharedPtr<const TArray<uint8>, ESPMode::ThreadSafe> FindOverride(const TCHAR* Filename)
	{
		// Cheap filename check first; this runs for every file the engine opens.
		if (!Filename || !FStringView(Filename).EndsWith(TargetFilename, ESearchCase::IgnoreCase))
		{
			return nullptr;
		}
		if (!Normalize(Filename).Equals(TargetPath, ESearchCase::IgnoreCase))
		{
			return nullptr;
		}

		TArray<uint8> Result;
		{
			FReadScopeLock Lock(PrefixLock);
			if (!bEnabled)
			{
				return nullptr;
			}
			Result = Prefix;
		}

		// Fall back to the real engine file if the plugin shader is missing.
		TUniquePtr<IFileHandle> Source(LowerLevel->OpenRead(*SourcePath));
		if (!Source)
		{
			return nullptr;
		}
		const int64 SourceSize = Source->Size();
		const int32 PrefixSize = Result.Num();
		Result.AddUninitialized(SourceSize);
		if (!Source->Read(Result.GetData() + PrefixSize, SourceSize))
		{
			return nullptr;
		}

		// Drop a UTF-8 BOM from the source; it would land in the middle of the file.
		static const uint8 Bom[] = { 0xEF, 0xBB, 0xBF };
		if (SourceSize >= 3 && FMemory::Memcmp(Result.GetData() + PrefixSize, Bom, 3) == 0)
		{
			Result.RemoveAt(PrefixSize, 3);
		}

		return MakeShared<const TArray<uint8>, ESPMode::ThreadSafe>(MoveTemp(Result));
	}

	IPlatformFile* LowerLevel = nullptr;
	const FString TargetPath;
	const FString TargetFilename;
	const FString SourcePath;
	FRWLock PrefixLock;
	TArray<uint8> Prefix;
	bool bEnabled = false;
};
