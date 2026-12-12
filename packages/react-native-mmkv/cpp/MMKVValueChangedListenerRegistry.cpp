//
//  MMKVValueChangedListenerRegistry.cpp
//  react-native-mmkv
//
//  Created by Marc Rousavy on 21.08.2025.
//

#include "MMKVValueChangedListenerRegistry.hpp"
#include <utility>

namespace margelo::nitro::mmkv {

// static members
std::atomic<ListenerID> MMKVValueChangedListenerRegistry::_listenersCounter = 0;
std::mutex MMKVValueChangedListenerRegistry::_listenersMutex;
std::unordered_map<MMKVID, std::vector<ListenerSubscription>> MMKVValueChangedListenerRegistry::_listeners;

ListenerID MMKVValueChangedListenerRegistry::addListener(const std::string& mmkvID,
                                                         const std::function<void(const std::string& /* key */)>& callback) {
  std::lock_guard<std::mutex> lock(_listenersMutex);
  // 1. Get (or create) the listeners array for these MMKV instances
  auto& listeners = _listeners[mmkvID];
  // 2. Get (and increment) the listener ID counter
  auto id = _listenersCounter.fetch_add(1);
  // 3. Add the listener to our array
  listeners.push_back(ListenerSubscription{
      .id = id,
      .callback = callback,
  });
  // 4. Return the ID used to unsubscribe later on
  return id;
}

void MMKVValueChangedListenerRegistry::removeListener(const std::string& mmkvID, ListenerID id) {
  std::vector<ListenerSubscription> removed;
  {
    std::lock_guard<std::mutex> lock(_listenersMutex);
    // 1. Get the listeners array for these MMKV instances
    auto entry = _listeners.find(mmkvID);
    if (entry == _listeners.end()) {
      // There's no more listeners for this instance anyways.
      return;
    }
    // 2. Remove all listeners where the ID matches. Should only be one.
    auto& listeners = entry->second;
    for (auto it = listeners.begin(); it != listeners.end();) {
      if (it->id == id) {
        removed.reserve(removed.size() + 1);
        removed.push_back(std::move(*it));
        it = listeners.erase(it);
      } else {
        ++it;
      }
    }
    if (listeners.empty()) {
      _listeners.erase(entry);
    }
  }
}

void MMKVValueChangedListenerRegistry::notifyOnValueChanged(const std::string& mmkvID, const std::string& key) {
  // 1. Snapshot listeners under the lock so callbacks run without holding the mutex
  //    (callbacks may re-entrantly add or remove listeners).
  std::vector<ListenerSubscription> listeners;
  {
    std::lock_guard<std::mutex> lock(_listenersMutex);
    auto entry = _listeners.find(mmkvID);
    if (entry == _listeners.end()) {
      // There are no listeners. Return
      return;
    }
    listeners = entry->second;
  }
  // 2. Call each listener.
  for (const auto& listener : listeners) {
    listener.callback(key);
  }
}

} // namespace margelo::nitro::mmkv
