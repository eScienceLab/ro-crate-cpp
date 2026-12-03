#pragma once

#include <nlohmann/json.hpp>

#include <format>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <map>
#include <unordered_map>
#include <vector>
#include <algorithm>

namespace rocrate {

  // ---------------------------------------------------------------------------
  // Errors
  // ---------------------------------------------------------------------------

  enum class ErrorCode {
    TypesEmpty,
    PropertyNameEmpty,
    PropertyValueEmpty,
    IdPropertyDirectSet,
    EntityMissingId,
    EntityIdEmpty,
    EntityAlreadyExists,
    EntityNotFound,
    ContextKeyEmpty,
    ContextValueEmpty,
    FileOpenWriteFailed,
    FileOpenReadFailed,
    FileParseFailed,
    InvalidCrateStructure,
    EntityMissingIdField,
    EntityMissingTypeField
  };

  /**
   * Returns the message template for the given error code.
   * Templates with placeholders are substituted via std::format at the throw site.
   */
  constexpr std::string_view error_message(ErrorCode code) {
    switch (code) {
      case ErrorCode::TypesEmpty:
        return "Entity must have at least one type.";
      case ErrorCode::PropertyNameEmpty:
        return "Property name cannot be empty.";
      case ErrorCode::PropertyValueEmpty:
        return "Property value cannot be empty.";
      case ErrorCode::IdPropertyDirectSet:
        return "Cannot set '@id' property directly. "
               "Use ROCrate::createEntity to assign an ID.";
      case ErrorCode::EntityMissingId:
        return "Entity does not have an '@id' property set.";
      case ErrorCode::EntityIdEmpty:
        return "Entity ID cannot be empty.";
      case ErrorCode::EntityAlreadyExists:
        return "Entity with id '{}' already exists in the RO-Crate.";
      case ErrorCode::EntityNotFound:
        return "Entity with id '{}' not found in the RO-Crate.";
      case ErrorCode::ContextKeyEmpty:
        return "Context key cannot be empty.";
      case ErrorCode::ContextValueEmpty:
        return "Context value cannot be empty.";
      case ErrorCode::FileOpenWriteFailed:
        return "Failed to open file for writing: {}";
      case ErrorCode::FileOpenReadFailed:
        return "Failed to open file for reading: {}";
      case ErrorCode::FileParseFailed:
        return "Failed to parse JSON from file: {}. Error: {}";
      case ErrorCode::InvalidCrateStructure:
        return "Invalid RO-Crate structure: missing '@context' or '@graph' fields.";
      case ErrorCode::EntityMissingIdField:
        return "Entity in RO-Crate JSON is missing '@id' field.";
      case ErrorCode::EntityMissingTypeField:
        return "Entity in RO-Crate JSON is missing '@type' field.";
    }

    return "Unknown error";
  }

  // ---------------------------------------------------------------------------
  // Entity
  // ---------------------------------------------------------------------------

  using Property = std::string;
  using Value = std::string;
  enum class ValueType { Literal, Reference };

  struct PropertyValue {
    Value value;
    ValueType type;
  };

  using Properties = std::unordered_map<Property, std::vector<PropertyValue>>;

  /**
   * Represents an entity in the RO-Crate.
   * An entity can have multiple types and properties, where each property can have multiple values.
   * Properties can be set as either literal values or references to other entities.
   *
   * Entities are created and added via ROCrate::createEntity,
   * which constructs the Entity and returns a mutable reference to it.
   */
  class Entity {

  public:
    Entity() = delete;
    ~Entity() = default;

    /**
     * Sets a property-value pair for the entity.
     *
     * @param property The name of the property to set.
     * @param value The value to assign to the property.
     * @param valueType The type of the value (Literal or Reference).
     * @throw std::invalid_argument if the property name or value is empty, or if attempting to set '@id' directly.
     */    
    void set(Property property, Value value, ValueType type = ValueType::Literal);

    /**
      * Sets a property to reference another entity.
      *
      * @param property The name of the property to set.
      * @param entity The entity to reference.
      * @throw std::invalid_argument if the property name is empty.
      * @throw std::runtime_error if the referenced entity does not have an '@id' property set.
      */
    void set(Property property, const Entity& entity);

    /**
      * Sets multiple properties for the entity at once. 
      *
      * @param properties A map of property names to their corresponding values.
      * @throw std::invalid_argument if any property name or value is empty, or if attempting to set '@id' directly.
      */
    void set(std::map<Property, Value> properties);

    /**
      * Retrieves the properties of the entity.
      *
      * @return A copy of the properties map, where each property maps to a vector of PropertyValue objects.
      */
    Properties getProperties() const;

  private:
    friend class ROCrate;

    /**
     * Constructs an Entity with the specified types.
     *
     * Private since entities are always constructed and owned by an RO-Crate
     * via ROCrate::createEntity.
     *
     * @param types A vector of strings representing the types of the entity.
     * @throw std::invalid_argument if the types vector is empty.
     */
    explicit Entity(std::vector<std::string> types);

    /**
     * Assigns an '@id' to the entity.
     *
     * @param id The identifier to assign to the entity.
     * @throw std::invalid_argument if the id is empty.
     */
    void assignId(const std::string& id);

    /**
      * Validates a set request for a property-value pair.
      *
      * @param property The name of the property to validate.
      * @param value The value to validate.
      * @throw std::invalid_argument if the property name or value is empty, or if attempting to set '@id' directly.
      */
    void validateSetRequest(Property property, Value value);
    
    Properties properties_;
  };

  inline Entity::Entity(std::vector<std::string> types) {
    // Validate types (reject empty)
    if ( types.empty() ) {
      throw std::invalid_argument(std::string(error_message(ErrorCode::TypesEmpty)));
    }

    // Set the types of the entity
    std::vector<PropertyValue> typeValues;
    for (const auto& type : types)
      typeValues.push_back({type, ValueType::Literal});
    properties_.emplace("@type", typeValues);
  }

  inline void Entity::validateSetRequest(Property property, Value value) {
    if (property.empty()) 
      throw std::invalid_argument(std::string(error_message(ErrorCode::PropertyNameEmpty)));
    if (value.empty()) 
      throw std::invalid_argument(std::string(error_message(ErrorCode::PropertyValueEmpty)));
    if (property == "@id")
      throw std::invalid_argument(std::string(error_message(ErrorCode::IdPropertyDirectSet)));
  };

  inline void Entity::set(Property property, Value value, ValueType valueType) {
    // Validate property and value
    validateSetRequest(property, value);
    
    // Check property is not duplicate - ignore if so
    auto it = properties_.find(property);
    if (it != properties_.end()) {
      for (const auto& existingValue : it->second) {
        if (existingValue.value == value && existingValue.type == valueType) {
          // Duplicate found, ignore
          return;
        }
      }
    }

    // Add the value to the property in the properties map
    properties_[property].push_back({value, valueType});
  }

  inline void Entity::set(Property property, const Entity& entity) {
    // Validate property name
    if (property.empty()) {
      throw std::invalid_argument(std::string(error_message(ErrorCode::PropertyNameEmpty)));
    }

    // Check if the entity has an '@id' property set
    const auto id = entity.properties_.find("@id");
    if (id == entity.properties_.end() || id->second.empty())
      throw std::runtime_error(std::string(error_message(ErrorCode::EntityMissingId)));

    // Add JSON reference to the entity's '@id' to the property in the properties map
    set(property, id->second.front().value, ValueType::Reference);
  }

  inline void Entity::set(std::map<Property, Value> properties) {
    for (const auto& [property, value] : properties) {
      validateSetRequest(property, value);
    }

    for (const auto& [property, value] : properties) {
      set(property, value, ValueType::Literal);
    }
  }

  inline Properties Entity::getProperties() const {
    return properties_;
  }

  inline void Entity::assignId(const std::string& id) {
    // Validate id
    if (id.empty()) {
      throw std::invalid_argument(std::string(error_message(ErrorCode::EntityIdEmpty)));
    }

    // Assign the '@id' property to the entity's properties map
    properties_["@id"] = {{id, ValueType::Literal}};
  }
  
  // ---------------------------------------------------------------------------
  // RO-Crate
  // ---------------------------------------------------------------------------

  using EntityRegister = std::unordered_map<std::string, Entity>;

  /**
   * Represents an RO-Crate, a structured collection of entities and metadata.
   *
   * The ROCrate class manages a collection of entities, including a root metadata entity and a root dataset entity.
   * It provides methods to add entities, retrieve entities by their identifiers, and manage the relationships between entities.
   */
  class ROCrate {
  public:
    /**
     * Constructs an RO-Crate with a root metadata entity and a root dataset entity.
     *
     * The constructor initializes the RO-Crate with an empty entity register, creates the root metadata entity
     * (ro-crate-metadata.json) and the root dataset entity, and adds the root dataset entity to the root metadata entity.
     *
     * If no rootDataEntityId is provided, a standard RO-Crate is produced, if
     * a rootDataEntityId is provided, a detached RO-Crate is produced, assuming
     * that rootDataEntityId is a valid URI
     *
     * @param rootDataEntityId The identifier for the root dataset entity. Defaults to "./" if not provided.
     */
    ROCrate(std::string rootDataEntityId = "./");
    
    /**
     * Constructs an entity with the given types and adds it to the RO-Crate's entity register.
     *
     * @param id The identifier for the entity.
     * @param types A vector of strings representing the types of the entity.
     * @return A mutable reference to the newly created entity, now owned by the RO-Crate.
     * @throw std::invalid_argument if the id is empty, or if the types vector is empty.
     * @throw std::runtime_error if an entity with the given id already exists in the RO-Crate.
     */
    Entity& createEntity(const std::string& id, std::vector<std::string> types);

    /**
      * Checks if an entity with the specified id exists in the RO-Crate's entity register.
      *
      * @param id The identifier of the entity to check.
      * @return true if an entity with the given id exists, false otherwise.
      */
    bool hasEntity(const std::string& id);

    /**
      * Retrieves an entity from the RO-Crate's entity register by its id.
      *
      * @param id The identifier of the entity to retrieve.
      * @return A reference to the entity with the specified id.
      * @throw std::runtime_error if no entity with the given id exists in the RO-Crate.
      */
    Entity& getEntity(const std::string& id);

    /**
     * Gets the register of entities in the RO-Crate.
     *
     * @return A copy of the entity register
     */
    EntityRegister getEntities() const;

    /**
     * Adds a context entry to the RO-Crate's root metadata entity, without a prefix.
     *
     * @param value The context value associated with the key.
     * @throw std::invalid_argument if the value is empty.
     */
    void addContext(const std::string& value);

    /**
     * Adds a context entry to the RO-Crate's root metadata entity, with a prefix.
     *
     * @param key The context key to add.
     * @param value The context value associated with the key.
     * @throw std::invalid_argument if the key or value is empty.
     */
    void addContext(const std::string& key, const std::string& value);

    /**
     * Retrieves the context entries 
     *
     * @return A copy of the context entries map
     */
    std::map<std::string, std::string> getContext() const;

    /**
      * Retrieves the remote context entries
      *
      * @return A copy of the remote context entries vector
      */
    std::vector<std::string> getRemoteContext() const;

    /**
     * Serializes the RO-Crate to a JSON file at the specified path.
     *
     * @param path The file path where the RO-Crate JSON will be written.
     * @throw std::runtime_error if there is an error writing to the file.
     */
    void writeOut(const std::string& path);

    /**
      * Reads an RO-Crate from a JSON file at the specified path and populates
      * the current RO-Crate instance with the entities and context from the file.
      *
      * @param path The file path from which to read the RO-Crate JSON.
      * @throw std::runtime_error if there is an error reading from the file or parsing the JSON.
     */
    void readIn(const std::string& path);

  private:
    friend void to_json(nlohmann::json& j, const ROCrate& crate);
    friend void from_json(const nlohmann::json& j, ROCrate& crate);
    
    nlohmann::json serializeEntity(
        const std::string& id,
        const Entity& entity
    ) const;

    nlohmann::json serializePropertyValues(
        const std::vector<PropertyValue>& values
    ) const;

    nlohmann::json serializePropertyValue(
        const PropertyValue& value
    ) const;

    void updateProperties(
      Entity& entity,
      const nlohmann::json& jsonEntity
    );

    EntityRegister entities_;
    std::vector<std::string> remoteContext_ = {
      "https://w3id.org/ro/crate/1.3/context",
    };
    std::map<std::string, std::string> context_;
  };

  inline ROCrate::ROCrate(std::string rootDataEntityId) {
    // Initialise the RO-Crate with an empty entity register
    entities_ = {};

    // Create the root metadata entity (ro-crate-metadata.json) and the root dataset entity
    Entity& rootEntity = createEntity("ro-crate-metadata.json", {"CreativeWork"});
    Entity& datasetEntity = createEntity(rootDataEntityId, {"Dataset"});

    rootEntity.set(
        "conformsTo",
        "https://w3id.org/ro/crate/1.3",
        ValueType::Reference
    );

    // Add the root dataset entity to the root metadata entity
    rootEntity.set("about", datasetEntity);
  }

  inline Entity& ROCrate::createEntity(const std::string& id, std::vector<std::string> types) {
    // Validate the id (reject empty)
    if (id.empty()) {
      throw std::invalid_argument(std::string(error_message(ErrorCode::EntityIdEmpty)));
    }

    // Check if the entity with the given id already exists in the register
    if (hasEntity(id)) {
      throw std::runtime_error(std::format(error_message(ErrorCode::EntityAlreadyExists), id));
    }

    // Construct the entity and assign it the given ID
    Entity entity(std::move(types));
    entity.assignId(id);

    // Add the entity to the RO-Crate's entity register and return a reference to it
    entities_.emplace(id, std::move(entity));
    return entities_.at(id);
  }

  inline bool ROCrate::hasEntity(const std::string& id) {
    return entities_.find(id) != entities_.end();
  }

  inline Entity& ROCrate::getEntity(const std::string& id) {
    auto it = entities_.find(id);
    if (it == entities_.end()) {
      throw std::runtime_error(std::format(error_message(ErrorCode::EntityNotFound), id));
    }
    return it->second;
  }

  inline EntityRegister ROCrate::getEntities() const {
    return entities_;
  }

  inline void ROCrate::addContext(const std::string& value) {
    if (value.empty()) {
      throw std::invalid_argument("Context value cannot be empty.");
    }

    // Ignore if duplicate context value is already present
    if (std::find(remoteContext_.begin(), remoteContext_.end(), value) != remoteContext_.end()) {
      return; // Context value already exists, do not add it again
    }

    // Add the context entry to the RO-Crate's root metadata entity
    remoteContext_.push_back(value);
  }

  inline void ROCrate::addContext(const std::string& key, const std::string& value) {
    if (key.empty()) {
      throw std::invalid_argument(std::string(error_message(ErrorCode::ContextKeyEmpty)));
    }
    if (value.empty()) {
      throw std::invalid_argument(std::string(error_message(ErrorCode::ContextValueEmpty)));
    }

    // Add the context entry to the RO-Crate's root metadata entity
    context_[key] = value;
  }

  inline std::vector<std::string> ROCrate::getRemoteContext() const {
    return remoteContext_;
  }

  inline std::map<std::string, std::string> ROCrate::getContext() const {
    return context_;
  }

  inline void ROCrate::writeOut(const std::string& path) {
    nlohmann::json outCrate = *this;


    // Write the JSON representation of the RO-Crate to a file
    std::ofstream outFile(path);
    if (!outFile) 
      throw std::runtime_error(std::format(error_message(ErrorCode::FileOpenWriteFailed), path));

    outFile << outCrate.dump(4); // Pretty print with 4 spaces indentation
  }

  inline void to_json(nlohmann::json& j, const ROCrate& crate) {
    // Create the JSON representation of the RO-Crate
    nlohmann::json outCrate = {
        {"@graph", nlohmann::json::array()}
    };

    // Add the context entries to the JSON representation
    if (!crate.remoteContext_.empty() || !crate.context_.empty()) {
      // Remote contexts: bare string if only one, array if multiple
      if (crate.remoteContext_.size() == 1 && crate.context_.empty()) {
        outCrate["@context"] = crate.remoteContext_.front();
      } else {
        outCrate["@context"] = nlohmann::json::array();
        for (const auto& remote : crate.remoteContext_) {
          outCrate["@context"].push_back(remote);
        }
      }

      // Local contexts
      for (const auto& [key, value] : crate.context_) {
        outCrate["@context"].push_back({{key, value}});
      }
    }

    // Iterate over the entities, conver to json and append to the graph
    for (const auto& [id, entity] : crate.entities_) {
      outCrate["@graph"].push_back(crate.serializeEntity(id, entity));
    }

    j = outCrate;
  }

  inline void ROCrate::readIn(const std::string& path) {
    // Read the JSON representation of the RO-Crate from a file
    std::ifstream inFile(path);
    if (!inFile) 
      throw std::runtime_error(std::format(error_message(ErrorCode::FileOpenReadFailed), path));

    // Check if valid JSON
    nlohmann::json inCrate;
    try {
      inFile >> inCrate;
    } catch (const nlohmann::json::parse_error& e) {
      throw std::runtime_error(std::format(error_message(ErrorCode::FileParseFailed), path, e.what()));
    }

    // Validate the RO-Crate structure and populate the current instance
    from_json(inCrate, *this);
  }

  inline void from_json(const nlohmann::json& j, ROCrate& crate) {
    // Validate the RO-Crate structure
    if (!j.contains("@context") || !j.contains("@graph")) {
      throw std::runtime_error(std::string(error_message(ErrorCode::InvalidCrateStructure)));
    }

    // Upsert the context entries from the JSON representation into the RO-Crate
    if (j["@context"].is_array()) {
      for (const auto& contextEntry : j["@context"]) {
        if (contextEntry.is_object()) {
          for (const auto& [key, value] : contextEntry.items()) {
            crate.addContext(key, value.get<std::string>());
          }
        } else if (contextEntry.is_string()) {
          crate.addContext(contextEntry.get<std::string>());
        } else {
          throw std::runtime_error("Invalid context entry in RO-Crate JSON: " + contextEntry.dump());
        }
      }
    }

    // Iterate over the entities in the JSON representation and add them to the RO-Crate
    for (const auto& entityJson : j["@graph"]) {
      // Validate that the entity has an '@id' field
      if (!entityJson.contains("@id")) {
        throw std::runtime_error(std::string(error_message(ErrorCode::EntityMissingIdField)));
      }
      std::string entityId = entityJson["@id"].get<std::string>();

      // Get the entity's types
      if (!entityJson.contains("@type")) {
        throw std::runtime_error(std::string(error_message(ErrorCode::EntityMissingTypeField)));
      }
      std::vector<std::string> entityTypes;
      for (const auto& type : entityJson["@type"]) {
        entityTypes.push_back(type.get<std::string>());
      }

      // Get the entity from the register if it already exists, otherwise create a new one
      if (crate.hasEntity(entityId)) {
        Entity& entity = crate.getEntity(entityId);
        crate.updateProperties(entity, entityJson);
      } else {
        Entity& entity = crate.createEntity(entityId, entityTypes);
        crate.updateProperties(entity, entityJson);
      }
    }
  }

  inline void ROCrate::updateProperties(Entity& entity, const nlohmann::json& entityJson) {
      // Iterate over the properties of the entity and add them to the Entity object
      for (const auto& [property, value] : entityJson.items()) {
        if (property == "@id") {
          continue; // Skip the @id property
        }

        // Handle the property value based on its type (array, object, or literal)
        if (value.is_array()) {
          // If array, iterate over the items and add them to the Entity object
          for (const auto& item : value) {
            if (item.is_object() && item.contains("@id")) {
              entity.set(property, item["@id"].get<std::string>(), ValueType::Reference);
            } else {
              entity.set(property, item.get<std::string>(), ValueType::Literal);
            }
          }
        } else if (value.is_object() && value.contains("@id")) {
          entity.set(property, value["@id"].get<std::string>(), ValueType::Reference);
        } else {
          entity.set(property, value.get<std::string>(), ValueType::Literal);
        }
      }
  }

  inline nlohmann::json ROCrate::serializePropertyValue(
      const PropertyValue& value
  ) const {
    if (value.type == ValueType::Reference) {
      return {{"@id", value.value}};
    }

    return value.value;
  }

  inline nlohmann::json ROCrate::serializePropertyValues(
      const std::vector<PropertyValue>& values
  ) const {
    nlohmann::json serialized = nlohmann::json::array();

    for (const auto& value : values) {
      serialized.push_back(serializePropertyValue(value));
    }

    if (serialized.size() == 1) {
      return serialized.front();
    }

    return serialized;
  }

  inline nlohmann::json ROCrate::serializeEntity(
      const std::string& id,
      const Entity& entity
  ) const {
    nlohmann::json serialized;
    serialized["@id"] = id;

    for (const auto& [property, values] : entity.properties_) {
      if (property == "@id") {
        continue;
      }

      serialized[property] = serializePropertyValues(values);
    }

    return serialized;
  }
}
