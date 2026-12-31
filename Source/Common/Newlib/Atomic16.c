////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Atomic operations on 16 bytes, which the compiler calls a function for. libatomic has them elsewhere. Every CPU of 64 bits that TightOS
        runs on has CMPXCHG16B, so they need no lock.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef unsigned __int128 Value16;

//The compiler knows these names, so the functions have other names in C.
Value16 AtomicLoad16(const volatile void *pValue, int iOrder) __asm__("__atomic_load_16");
void AtomicStore16(volatile void *pValue, Value16 New, int iOrder) __asm__("__atomic_store_16");

//Writes 0 over 0 and otherwise nothing: either way it gets what is there. The memory must be writable.
__attribute__((target("cx16"))) Value16 AtomicLoad16(const volatile void *pValue, int iOrder)
{
	(void)iOrder;
	return __sync_val_compare_and_swap((volatile Value16 *)pValue, 0, 0);
}

__attribute__((target("cx16"))) void AtomicStore16(volatile void *pValue, Value16 New, int iOrder)
{
	(void)iOrder;
	volatile Value16 *pTarget = (volatile Value16 *)pValue;
	Value16 Old = *pTarget;
	Value16 Found;
	while((Found = __sync_val_compare_and_swap(pTarget, Old, New)) != Old)
	{
		Old = Found;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
