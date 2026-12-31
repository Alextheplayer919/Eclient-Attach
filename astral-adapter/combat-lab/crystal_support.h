#pragma once
// Support layer for the crystal suite: the subset of the Nibiru
// (GatoClient-derived) offhand infrastructure the crystal modules need.
// Vendored from Nibiru's offhand_gatyo.h with the totem/shield transaction
// machinery removed (the crystal suite never equips offhand items). ARM64
// only; other ABIs get inert no-ops so the shared translation unit builds.
//
// Offsets are the pinned 1.21.111 ARM64 build, found by IDA in the Nibiru
// tree (RTTI/string anchored); see docs/CRYSTAL_AURAX.md.
#if defined(__aarch64__)
#include <chrono>
namespace GatyoInventory {
	enum : uintptr_t {
		ItemStackIsInstance = 0xD3E11AC,                  // ItemStackBase::isInstance(HashedString const&, bool)
		ItemStackIsNull = 0xD3E3D80,                      // ItemStackBase::isNull()
		ItemStackEmpty = 0x10724D88,                      // ItemStack::EMPTY_ITEM
	};
	static const int kPlayerInventory = 1392;    // Player -> PlayerInventory*
	static const int kInventoryContainer = 184;  // PlayerInventory -> Inventory* (36 slots)
	static const int kContainerGetItem = 8;      // vtable de Container: getItem(int) const
}

static const int kOffhandSlots = 36;

// The base of libminecraftpe.so is resolved once and cached, like the rest of
// the adapter does: getAbsoluteAddress without a cache walks /proc/self/maps
// on every call, which freezes the game when scanning slots per tick.
static uintptr_t OffhandBase() {
	static uintptr_t base = 0;
	if (!base) base = getAbsoluteAddress(MineLib, 0);
	return base;
}

template <typename T>
static T OffhandFn(uintptr_t offset) {
	return (T)(OffhandBase() + offset);
}

static void* OffhandContainer(LocalPlayer* player) {
	char* playerInventory = *(char**)((char*)player + GatyoInventory::kPlayerInventory);
	return playerInventory ? *(void**)(playerInventory + GatyoInventory::kInventoryContainer) : nullptr;
}

static void* OffhandSlotItem(void* container, int slot) {
	typedef void* (*GetItem)(void*, int);
	return (*(GetItem**)container)[GatyoInventory::kContainerGetItem](container, slot);
}
#else
static uintptr_t OffhandBase() { return 0; }
template <typename T>
static T OffhandFn(uintptr_t) { return (T)0; }
static void* OffhandContainer(LocalPlayer*) { return nullptr; }
static void* OffhandSlotItem(void*, int) { return nullptr; }
#endif
