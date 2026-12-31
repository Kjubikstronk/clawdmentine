#pragma once

// Keep the existing settings format for rollback. The name is the commit
// point: without it a restart opens setup instead of trying a mixed pair.
template<class Store, class Text>
bool saveWifi(Store& store, const Text& name, const Text& password) {
  if (store.isKey("ssid") && !store.remove("ssid")) return false;
  if (store.isKey("joined") && !store.remove("joined")) return false;
  store.putString("pass", password);
  // An empty password is valid, so distinguish it from a missing key.
  if (!store.isKey("pass") || store.getString("pass", "!") != password) return false;
  return store.putString("ssid", name) == name.length() && store.getString("ssid", "") == name;
}
