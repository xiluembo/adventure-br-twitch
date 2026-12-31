#include "advent/host/ballot.hpp"

#include <algorithm>

namespace advent {

void Ballot::cast(const std::string &user, const std::string &message, const Intent &intent)
{
	auto old = votes_.find(user);

	options_.try_emplace(intent.key, intent);
	if (old != votes_.end() && old->second.key == intent.key) {
		old->second.message = message;
		return;
	}
	votes_[user] = Vote{ message, intent.key, next_++, old == votes_.end() ? "" : old->second.key };
}

std::map<std::string, std::string> Ballot::switched() const
{
	std::map<std::string, std::string> all;

	for (const auto &[user, vote] : votes_)
		if (!vote.before.empty())
			all[user] = options_.at(vote.before).label;
	return all;
}

bool Ballot::retract_user(const std::string &user) { return votes_.erase(user) > 0; }

bool Ballot::retract_message(const std::string &message)
{
	return std::erase_if(votes_, [&](const auto &v) { return v.second.message == message; }) > 0;
}

bool Ballot::remove_option(const std::string &key)
{
	return std::erase_if(votes_, [&](const auto &v) { return v.second.key == key; }) > 0;
}

void Ballot::clear()
{
	votes_.clear();
	options_.clear();
}

std::vector<Ballot::Option> Ballot::ranking() const
{
	std::map<std::string, Option> found;
	std::vector<std::pair<std::uint64_t, const std::string *>> order;
	std::vector<Option> result;

	for (const auto &[user, vote] : votes_)
		order.emplace_back(vote.order, &user);
	std::sort(order.begin(), order.end());
	for (const auto &[when, user] : order) {
		const std::string &key = votes_.at(*user).key;
		Option &o = found[key];

		if (o.voters.empty())
			o.intent = options_.at(key);
		o.voters.push_back(*user);
		o.reached = when; // o voto mais novo é o que completou a contagem
	}
	for (auto &[key, option] : found)
		result.push_back(std::move(option));
	std::sort(result.begin(), result.end(), [](const Option &a, const Option &b) {
		return a.voters.size() != b.voters.size() ? a.voters.size() > b.voters.size()
							  : a.reached < b.reached;
	});
	return result;
}

} // namespace advent
