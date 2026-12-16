#pragma once

// exFAT File Directory Entry（0x85）を検索して表示する
void ShowExFatFileDirectoryEntries();

// exFAT Stream Extension Entry（0xC0）を解析して表示する
void ShowExFatStreamExtensionEntries();

// exFAT File Name Entryを解析してファイル名を表示する
void ShowExFatFileNameEntries();