#include "array.hpp"
#include "dh.hpp"
#include <sstream>
#include <string>

using namespace std;

template <typename T> struct CacheNode {
  T value;
  int frequency;
  uint32_t lastUsedTimestamp;

  CacheNode() : value(T()), frequency(0), lastUsedTimestamp(0) {}

  CacheNode(T v, int f, uint32_t ts)
      : value(v), frequency(f), lastUsedTimestamp(ts) {}
};

template <typename T> class LFUCache {
private:
  DoubleHash<CacheNode<T>> cacheMap;

  Array<string> keyStore;

  int capacity;
  uint32_t globalTimestamp;

  // Находит и удаляет наименее  используемый
  void evict() {
    if (keyStore.size == 0)
      return;

    int minFreq = 2147483647;
    uint32_t minTimestamp = 4294967295;
    string lfuKey = "";
    int lfuKeyIndexInArray = -1;

    // Итерируем по всем ключам в кэше, чтобы найти кандидата на вытеснение
    for (uint32_t i = 0; i < keyStore.size; i++) {
      string currentKey = MGET_BY_IND(keyStore, i);
      CacheNode<T> *node = cacheMap.find(currentKey);

      if (node) {
        // Нашли новый LFU
        if (node->frequency < minFreq) {
          minFreq = node->frequency;
          minTimestamp = node->lastUsedTimestamp;
          lfuKey = currentKey;
          lfuKeyIndexInArray = i;
        }
        // Частоты равны, применяем LRU-правило
        else if (node->frequency == minFreq) {
          if (node->lastUsedTimestamp < minTimestamp) {
            minTimestamp = node->lastUsedTimestamp;
            lfuKey = currentKey;
            lfuKeyIndexInArray = i;
          }
        }
      }
    }

    // Удаляем найденный LFU из обеих структур
    if (lfuKeyIndexInArray != -1) {
      cacheMap.remove(lfuKey);
      MDEL_BY_IND(keyStore, lfuKeyIndexInArray);
    }
  }

  string intToString(int n) {
    ostringstream ss;
    ss << n;
    return ss.str();
  }

public:
  LFUCache(int cap)
      : cacheMap(), keyStore(), capacity(cap), globalTimestamp(0) {}

  int get(int keyInt) {
    if (capacity == 0)
      return -1;

    string key = intToString(keyInt);
    CacheNode<T> *node = cacheMap.find(key);

    if (node == nullptr) {
      return -1; // Не найдено
    }

    // Увеличиваем его частоту и обновляем метку времени.
    node->frequency++;
    node->lastUsedTimestamp = ++globalTimestamp;
    return node->value;
  }

  // Устанавливает/обновляет значение по ключу.
  void set(int keyInt, T value) {
    if (capacity == 0)
      return;

    string key = intToString(keyInt);
    CacheNode<T> *node = cacheMap.find(key);

    if (node != nullptr) {
      // Ключ уже существует.
      // Обновляем значение, увеличиваем частоту, обновляем метку времени.
      node->value = value;
      node->frequency++;
      node->lastUsedTimestamp = ++globalTimestamp;
    } else {
      // Новый ключ.
      // Проверяем, не переполнен ли кэш.
      if (cacheMap.size() >= capacity) {
        // Кэш полон, нужно вытеснить LFU-элемент.
        evict();
      }

      // Добавляем новый элемент.
      // Частота = 1, метка времени = текущая.
      CacheNode<T> newNode(value, 1, ++globalTimestamp);
      cacheMap.insert(key, newNode);
      MPUSH_BACK(keyStore, key); // Добавляем ключ в наш массив для отслеживания
    }
  }
};