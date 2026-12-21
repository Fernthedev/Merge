#include "Logger.h"
#include "vm/GlobalMetadataFileInternals.h"

void MDebugLog::LogMetadataHeader(const Il2CppGlobalMetadataHeader *header) {
    auto logger = Paper::ConstLoggerContext("Merge (MetadataHeader)");
    logger.debug("sanity: {}", header->sanity);
    logger.debug("version: {}", header->version);
    logger.debug("stringLiterals: offset {}, size {}, count {}", header->stringLiterals.offset, header->stringLiterals.size, header->stringLiterals.count);
    logger.debug("stringLiteralData: offset {}, size {}, count {}", header->stringLiteralData.offset, header->stringLiteralData.size, header->stringLiteralData.count);
    logger.debug("strings: offset {}, size {}, count {}", header->strings.offset, header->strings.size, header->strings.count);
    logger.debug("events: offset {}, size {}, count {}", header->events.offset, header->events.size, header->events.count);
    logger.debug("properties: offset {}, size {}, count {}", header->properties.offset, header->properties.size, header->properties.count);
    logger.debug("methods: offset {}, size {}, count {}", header->methods.offset, header->methods.size, header->methods.count);
    logger.debug("parameterDefaultValues: offset {}, size {}, count {}", header->parameterDefaultValues.offset, header->parameterDefaultValues.size, header->parameterDefaultValues.count);
    logger.debug("fieldDefaultValues: offset {}, size {}, count {}", header->fieldDefaultValues.offset, header->fieldDefaultValues.size, header->fieldDefaultValues.count);
    logger.debug("fieldAndParameterDefaultValueData: offset {}, size {}, count {}", header->fieldAndParameterDefaultValueData.offset, header->fieldAndParameterDefaultValueData.size, header->fieldAndParameterDefaultValueData.count);
    logger.debug("fieldMarshaledSizes: offset {}, size {}, count {}", header->fieldMarshaledSizes.offset, header->fieldMarshaledSizes.size, header->fieldMarshaledSizes.count);
    logger.debug("parameters: offset {}, size {}, count {}", header->parameters.offset, header->parameters.size, header->parameters.count);
    logger.debug("fields: offset {}, size {}, count {}", header->fields.offset, header->fields.size, header->fields.count);
    logger.debug("genericParameters: offset {}, size {}, count {}", header->genericParameters.offset, header->genericParameters.size, header->genericParameters.count);
    logger.debug("genericParameterConstraints: offset {}, size {}, count {}", header->genericParameterConstraints.offset, header->genericParameterConstraints.size, header->genericParameterConstraints.count);
    logger.debug("genericContainers: offset {}, size {}, count {}", header->genericContainers.offset, header->genericContainers.size, header->genericContainers.count);
    logger.debug("nestedTypes: offset {}, size {}, count {}", header->nestedTypes.offset, header->nestedTypes.size, header->nestedTypes.count);
    logger.debug("interfaces: offset {}, size {}, count {}", header->interfaces.offset, header->interfaces.size, header->interfaces.count);
    logger.debug("vtableMethods: offset {}, size {}, count {}", header->vtableMethods.offset, header->vtableMethods.size, header->vtableMethods.count);
    logger.debug("interfaceOffsets: offset {}, size {}, count {}", header->interfaceOffsets.offset, header->interfaceOffsets.size, header->interfaceOffsets.count);
    logger.debug("typeDefinitions: offset {}, size {}, count {}", header->typeDefinitions.offset, header->typeDefinitions.size, header->typeDefinitions.count);
    logger.debug("images: offset {}, size {}, count {}", header->images.offset, header->images.size, header->images.count);
    logger.debug("assemblies: offset {}, size {}, count {}", header->assemblies.offset, header->assemblies.size, header->assemblies.count);
    logger.debug("fieldRefs: offset {}, size {}, count {}", header->fieldRefs.offset, header->fieldRefs.size, header->fieldRefs.count);
    logger.debug("referencedAssemblies: offset {}, size {}, count {}", header->referencedAssemblies.offset, header->referencedAssemblies.size, header->referencedAssemblies.count);
    logger.debug("attributeData: offset {}, size {}, count {}", header->attributeData.offset, header->attributeData.size, header->attributeData.count);
    logger.debug("attributeDataRanges: offset {}, size {}, count {}", header->attributeDataRanges.offset, header->attributeDataRanges.size, header->attributeDataRanges.count);
    logger.debug("unresolvedIndirectCallParameterTypes: offset {}, size {}, count {}", header->unresolvedIndirectCallParameterTypes.offset, header->unresolvedIndirectCallParameterTypes.size, header->unresolvedIndirectCallParameterTypes.count);
    logger.debug("unresolvedIndirectCallParameterRanges: offset {}, size {}, count {}", header->unresolvedIndirectCallParameterRanges.offset, header->unresolvedIndirectCallParameterRanges.size, header->unresolvedIndirectCallParameterRanges.count);
    logger.debug("windowsRuntimeTypeNames: offset {}, size {}, count {}", header->windowsRuntimeTypeNames.offset, header->windowsRuntimeTypeNames.size, header->windowsRuntimeTypeNames.count);
    logger.debug("windowsRuntimeStrings: offset {}, size {}, count {}", header->windowsRuntimeStrings.offset, header->windowsRuntimeStrings.size, header->windowsRuntimeStrings.count);
    logger.debug("exportedTypeDefinitions: offset {}, size {}, count {}", header->exportedTypeDefinitions.offset, header->exportedTypeDefinitions.size, header->exportedTypeDefinitions.count);
}
