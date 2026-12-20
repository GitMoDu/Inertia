#ifndef COMPACT_FIELD_STREAM_DEMO_H
#define COMPACT_FIELD_STREAM_DEMO_H

#include <InertiaModel.h>

namespace CompactFieldStreamDemo
{
	template<typename Output> bool Run(Output& out)
	{
		using namespace Inertia::Components::CompactFieldStream;
		using namespace Inertia::Components::CompactFieldStream::Vocabulary;
		const uint8_t temperatureCode = static_cast<uint8_t>(NumericEnum::TemperatureCentiKelvin);
		FixedEncoder<24> encoder;
		if (encoder.WriteVersion(1) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Device)) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Motor)) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBegin) != ResultEnum::Success
			|| encoder.WriteUnsigned(static_cast<uint8_t>(NumericEnum::Index), 2) != ResultEnum::Success
			|| encoder.WriteUnsigned(temperatureCode, 29815) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.Finish() != ResultEnum::Success) return false;

		out.println("CompactFieldStream v1 lamp snapshot");
		out.print("  encoded bytes: ");
		const char hex[] = "0123456789ABCDEF";
		for (size_t i = 0; i < encoder.GetSize(); ++i)
		{
			const uint8_t byte = encoder.GetData()[i];
			if (i != 0) out.print(' ');
			out.print(hex[byte >> 4]);
			out.print(hex[byte & 0x0f]);
		}
		out.println();
		out.println("  decoded entries:");

		Decoder decoder(encoder.GetData(), encoder.GetSize());
		uint64_t version = 0;
		if (decoder.ReadVersion(version) != ResultEnum::Success) return false;
		out.print("  version: "); out.println(static_cast<uint32_t>(version));
		EntryStruct entry{};
		for (;;)
		{
			const ResultEnum result = decoder.Next(entry);
			if (result == ResultEnum::End) return true;
			if (result != ResultEnum::Success) return false;
			out.print("  type/code: ");
			out.print(static_cast<uint8_t>(entry.Type));
			out.print('/');
			out.print(entry.Code);
			if (entry.Type == EntryTypeEnum::Meta)
			{
				out.print(" parameter: ");
				out.println(static_cast<uint32_t>(entry.Parameter));
			}
			else
			{
				uint64_t value = 0;
				if (Decoder::ReadUnsigned(entry, value) != ResultEnum::Success) return false;
				out.print(" value: ");
				out.println(static_cast<uint32_t>(value));
			}
		}
	}
}
#endif
