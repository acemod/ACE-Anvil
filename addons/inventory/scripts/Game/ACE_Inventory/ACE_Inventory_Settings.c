class ACE_Inventory_Settings
{
	// Keybind names (ACE_Inventory-Keybind_Modifier*) state these sizes; update them together.
	static const int SMALL_BATCH_SIZE = 5;
	static const int LARGE_BATCH_SIZE = 10;
	static const int ALL_ARSENAL_LIMIT = 100;
	static const int ALL_ITEMS = -1;
	// Analogue triggers must be pressed at least this far to select a quantity.
	static const float MODIFIER_THRESHOLD = 0.5;

	static bool IsValidConfiguration()
	{
		return SMALL_BATCH_SIZE > 0 && LARGE_BATCH_SIZE > 0 && ALL_ARSENAL_LIMIT > 0;
	}

	static bool IsSupportedQuantity(int quantity)
	{
		return IsValidConfiguration() && (quantity == ALL_ITEMS || (quantity > 0 && (quantity == SMALL_BATCH_SIZE || quantity == LARGE_BATCH_SIZE)));
	}
}
