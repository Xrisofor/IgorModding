// (C) Xrisofor

#include "HelloNeighborRebornGameInstance.h"
#include "ModKit.h"

void UHelloNeighborRebornGameInstance::Init()
{
	Super::Init();

	if (!IsValid(ModKit))
	{
		ModKit = GetSubsystem<UModKit>();
		ModKit->FindMods();
	}
}

class UModKit* UHelloNeighborRebornGameInstance::GetModKit() const
{
	return ModKit;
}
