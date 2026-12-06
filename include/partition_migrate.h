#pragma once

// Moves the controller to the partition table in partitions.csv over Wi-Fi.
// Call first thing in setup(), before the file system and the tasks start.
// Does nothing if the table on the flash is already the right one.
void migratePartitionTable();
